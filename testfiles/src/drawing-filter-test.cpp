// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file drawing-filter-test.cpp
 * Regression tests for rendering filtered items through Inkscape::Drawing.
 *
 * When a filter's pixel buffer is rendered at a capped resolution,
 * compositing the result back requires a non-identity pixel-buffer->display
 * transform (FilterSlot::paint_result). A bug in that transform made filtered
 * elements get lighter with increasing zoom and eventually vanish completely,
 * because the result was sampled from outside the pixel buffer.
 */

#include <gtest/gtest.h>

#include <cstdlib>
#include <cstring>
#include <span>
#include <vector>

#include <cairo.h>
#include <2geom/int-rect.h>
#include <2geom/transforms.h>

#include "inkscape.h"
#include "document.h"
#include "filter-chemistry.h"
#include "object/sp-filter.h"
#include "object/sp-item.h"
#include "object/sp-item-group.h"
#include "object/sp-root.h"
#include "style.h"
#include "display/drawing.h"
#include "display/drawing-context.h"
#include "display/drawing-surface.h"
#include "display/nr-filter-types.h"
#include "util/filter-shadow.h"

namespace Inkscape {
namespace {

// A black rectangle with a gaussian blur on a white background.
const char* const FILTERED_DOC = R"svg(<?xml version="1.0" encoding="UTF-8"?>
<svg xmlns="http://www.w3.org/2000/svg" width="800" height="600" viewBox="0 0 800 600">
  <defs>
    <filter id="blur"><feGaussianBlur stdDeviation="4"/></filter>
  </defs>
  <rect width="800" height="600" fill="white"/>
  <rect x="100" y="100" width="200" height="80" fill="black" filter="url(#blur)"/>
</svg>
)svg";

// A black rectangle with a filter list: the first filter recolors the source
// alpha red, the second blurs the result. If either stage is skipped or runs
// out of order, the rendered pixels differ.
const char* const DUAL_FILTERED_DOC = R"svg(<?xml version="1.0" encoding="UTF-8"?>
<svg xmlns="http://www.w3.org/2000/svg" width="800" height="600" viewBox="0 0 800 600">
  <defs>
    <filter id="redden"><feFlood flood-color="#ff0000"/><feComposite in2="SourceAlpha" operator="in"/></filter>
    <filter id="soften"><feGaussianBlur stdDeviation="4"/></filter>
  </defs>
  <rect width="800" height="600" fill="white"/>
  <rect id="target" x="100" y="100" width="200" height="80" fill="black" filter="url(#redden) url(#soften)"/>
</svg>
)svg";

// A group carrying a filter. Ungrouping must merge the group's filter list
// into children that have no filter of their own (SPIFilter::merge ->
// attachUri), while a child that sets its own filter keeps it.
const char* const GROUP_FILTERED_DOC = R"svg(<?xml version="1.0" encoding="UTF-8"?>
<svg xmlns="http://www.w3.org/2000/svg" width="800" height="600" viewBox="0 0 800 600">
  <defs>
    <filter id="blur"><feGaussianBlur stdDeviation="4"/></filter>
    <filter id="other"><feFlood flood-color="#ff0000"/></filter>
  </defs>
  <g id="grp" filter="url(#blur)">
    <rect id="plain" x="100" y="100" width="200" height="80" fill="black"/>
    <rect id="inherits" x="100" y="200" width="200" height="80" fill="black" filter="inherit"/>
    <rect id="own" x="100" y="300" width="200" height="80" fill="black" filter="url(#other)"/>
  </g>
</svg>
)svg";

// A rect with an authored compound filter that happens to contain a blur
// primitive. Untagged filters classify by structure only.
const char* const COMPOUND_FILTER_DOC = R"svg(<?xml version="1.0" encoding="UTF-8"?>
<svg xmlns="http://www.w3.org/2000/svg" width="800" height="600" viewBox="0 0 800 600">
  <defs>
    <filter id="mixed"><feGaussianBlur stdDeviation="4"/><feOffset dx="2" dy="2"/></filter>
  </defs>
  <rect width="800" height="600" fill="white"/>
  <rect id="target" x="100" y="100" width="200" height="80" fill="black" filter="url(#mixed)"/>
</svg>
)svg";

// A green rect with the inner-shadow pipeline exactly as produced by
// ColorizableDropShadow::get_filter_text in "inner" mode.
const char* const INNER_SHADOW_DOC = R"svg(<?xml version="1.0" encoding="UTF-8"?>
<svg xmlns="http://www.w3.org/2000/svg" width="800" height="600" viewBox="0 0 800 600">
  <defs>
    <filter id="ishadow" style="color-interpolation-filters:sRGB;">
      <feFlood result="flood" in="SourceGraphic" flood-opacity="0.5" flood-color="#000000"/>
      <feGaussianBlur result="blur" in="SourceGraphic" stdDeviation="7.3"/>
      <feOffset result="offset" in="blur" dx="4" dy="2.58"/>
      <feComposite result="comp1" operator="out" in="flood" in2="offset"/>
      <feComposite result="comp2" operator="atop" in="comp1" in2="SourceGraphic"/>
    </filter>
  </defs>
  <rect width="800" height="600" fill="white"/>
  <rect id="target" x="100" y="100" width="200" height="80" fill="#90c695" filter="url(#ishadow)"/>
</svg>
)svg";

class FilteredDrawing {
public:
    FilteredDrawing(const char* svg)
    {
        doc = SPDocument::createNewDocFromMem(std::span<const char>(svg, strlen(svg)));
        EXPECT_TRUE((bool)doc);
        EXPECT_TRUE((bool)doc->getRoot());
        doc->ensureUpToDate();

        root = doc->getRoot();
        dkey = SPItem::display_key_new(1);
        drawing.setRoot(root->invoke_show(drawing, dkey, SP_ITEM_SHOW_DISPLAY));
        // Cap the filter pixel buffer at 1024 px, like the default app pref.
        drawing.setFilterQuality(Filters::FILTER_QUALITY_BETTER);
    }
    ~FilteredDrawing()
    {
        root->invoke_hide(dkey);
    }

    // Render `doc_area` (document coordinates) the same way the canvas does:
    // the zoom is part of the item ctm and the surface's logical units are
    // canvas pixels. The returned surface is owned by the caller.
    cairo_surface_t* draw(double scale, const Geom::Rect& doc_area)
    {
        const Geom::Affine affine = Geom::Scale(scale);
        const bool affine_changed = last_affine != affine;
        last_affine = affine;
        drawing.update(Geom::IntRect::infinite(), affine,
                       DrawingItem::STATE_ALL, affine_changed * DrawingItem::STATE_ALL);
        const Geom::IntRect carea = (doc_area * Geom::Scale(scale)).roundOutwards();
        cairo_surface_t* surface =
            cairo_image_surface_create(CAIRO_FORMAT_ARGB32, carea.width(), carea.height());
        {
            DrawingSurface ds(surface, carea.min());
            DrawingContext dc(ds);
            drawing.render(dc, carea);
        }
        return surface;
    }

    std::unique_ptr<SPDocument> doc;
private:
    SPRoot* root;
    Drawing drawing;
    Geom::Affine last_affine;
    unsigned dkey;
};

// Mean of the premultiplied color channels; 0 = black, 255 = white.
double mean_luminance(cairo_surface_t* surface, const Geom::IntRect& area)
{
    cairo_surface_flush(surface);
    const int stride = cairo_image_surface_get_stride(surface);
    const unsigned char* data = cairo_image_surface_get_data(surface);
    double sum = 0;
    int n = 0;
    for (int y = area.top(); y < area.bottom(); y++) {
        for (int x = area.left(); x < area.right(); x++) {
            const unsigned char* p = data + y * stride + x * 4;
            sum += p[2] * 0.2126 + p[1] * 0.7152 + p[0] * 0.0722; // B, G, R order
            n++;
        }
    }
    return n ? sum / n : 0.0;
}

double mean_luminance(cairo_surface_t* surface)
{
    return mean_luminance(
        surface, Geom::IntRect::from_xywh(0, 0, cairo_image_surface_get_width(surface),
                                          cairo_image_surface_get_height(surface)));
}

// A viewport inside the blurred rect must stay dark at high zoom; the filter
// result used to be sampled from outside the pixel buffer and painted nothing.
TEST(DrawingFilterTest, FilteredItemVisibleAtHighZoom)
{
    if (!Inkscape::Application::exists()) {
        Inkscape::Application::create(false);
    }
    FilteredDrawing d(FILTERED_DOC);

    // Blur stdDeviation 4 means ~12 document units of soft edge; this window
    // sits well inside the opaque interior of the rect at every zoom.
    const Geom::Rect interior(190, 130, 210, 150);

    for (double scale : {1.0, 4.0, 8.0, 16.0}) {
        cairo_surface_t* surface = d.draw(scale, interior);
        const double mean = mean_luminance(surface);
        cairo_surface_destroy(surface);
        EXPECT_LT(mean, 50) << "filtered item missing at zoom " << scale;
    }
}

// The blurred left edge of the rect must appear at its actual position: dark
// inside, fading to the white background outside. A shifted filter result
// flattens or displaces that transition.
TEST(DrawingFilterTest, FilteredItemEdgePositionedAtHighZoom)
{
    if (!Inkscape::Application::exists()) {
        Inkscape::Application::create(false);
    }
    FilteredDrawing d(FILTERED_DOC);

    // Window straddling the rect's left edge (doc x = 100).
    const Geom::Rect edge(95, 130, 105, 140);
    const int edge_px = 100; // edge position in the unscaled window

    for (double scale : {1.0, 16.0}) {
        cairo_surface_t* surface = d.draw(scale, edge);
        const int w = cairo_image_surface_get_width(surface);
        const int h = cairo_image_surface_get_height(surface);
        const int e = static_cast<int>(edge_px * scale / 1.0) -
                      static_cast<int>(edge.left() * scale);
        // Compare strips just inside and just outside the blurred edge.
        const Geom::IntRect outside = Geom::IntRect::from_xywh(0, h / 4, e / 2, h / 2);
        const Geom::IntRect inside = Geom::IntRect::from_xywh(e + (w - e) / 2, h / 4, (w - e) / 2, h / 2);
        const double out_mean = mean_luminance(surface, outside);
        const double in_mean = mean_luminance(surface, inside);
        cairo_surface_destroy(surface);
        EXPECT_GT(out_mean, in_mean + 100)
            << "blurred edge not found at expected position, zoom " << scale
            << " (outside=" << out_mean << " inside=" << in_mean << ")";
    }
}

// Mean of a single premultiplied channel: 0 = B, 1 = G, 2 = R.
double mean_channel(cairo_surface_t* surface, const Geom::IntRect& area, int channel)
{
    cairo_surface_flush(surface);
    const int stride = cairo_image_surface_get_stride(surface);
    const unsigned char* data = cairo_image_surface_get_data(surface);
    double sum = 0;
    int n = 0;
    for (int y = area.top(); y < area.bottom(); y++) {
        for (int x = area.left(); x < area.right(); x++) {
            sum += data[y * stride + x * 4 + channel];
            n++;
        }
    }
    return n ? sum / n : 0.0;
}

// A style-level check that the filter property parses as a two-entry list,
// preserving document order.
TEST(DrawingFilterTest, DualFilterListParses)
{
    if (!Inkscape::Application::exists()) {
        Inkscape::Application::create(false);
    }
    FilteredDrawing d(DUAL_FILTERED_DOC);

    auto item = cast<SPItem>(d.doc->getObjectById("target"));
    ASSERT_TRUE(item);
    ASSERT_TRUE(item->style->filter.set);
    ASSERT_EQ(item->style->getFilterCount(), 2);
    ASSERT_TRUE(item->isFiltered());

    auto redden = d.doc->getObjectById("redden");
    auto soften = d.doc->getObjectById("soften");
    EXPECT_EQ(item->style->getFilter(0), redden);
    EXPECT_EQ(item->style->getFilter(1), soften);
    EXPECT_TRUE(item->style->hasFilter(cast<SPFilter>(redden)));
    EXPECT_TRUE(item->style->hasFilter(cast<SPFilter>(soften)));

    // The list serializes back to both urls in order.
    EXPECT_EQ(item->style->filter.getValue(), "url(#redden) url(#soften)");
}

// Ungrouping a filtered group merges the group's filter list into children
// that have no filter of their own. 'filter:inherit' resolves the same way;
// a child with its own filter is left alone.
TEST(DrawingFilterTest, UngroupMergesGroupFilterIntoChildren)
{
    if (!Inkscape::Application::exists()) {
        Inkscape::Application::create(false);
    }
    FilteredDrawing d(GROUP_FILTERED_DOC);

    auto blur = d.doc->getObjectById("blur");
    auto other = d.doc->getObjectById("other");
    auto group = cast<SPGroup>(d.doc->getObjectById("grp"));
    ASSERT_TRUE(group);

    std::vector<SPItem*> children;
    sp_item_group_ungroup(group, children);
    ASSERT_EQ(children.size(), 3);
    d.doc->ensureUpToDate();

    // The unset and the 'inherit' child both picked up the group's filter.
    for (const char* id : {"plain", "inherits"}) {
        auto item = cast<SPItem>(d.doc->getObjectById(id));
        ASSERT_TRUE(item) << id;
        EXPECT_TRUE(item->style->filter.set) << id;
        EXPECT_EQ(item->style->getFilterCount(), 1) << id;
        EXPECT_EQ(item->style->getFilter(0), blur) << id;
        EXPECT_TRUE(item->style->hasFilter(cast<SPFilter>(blur))) << id;
        EXPECT_EQ(item->style->filter.getValue(), "url(#blur)") << id;
    }

    // A child with its own filter keeps it.
    auto own = cast<SPItem>(d.doc->getObjectById("own"));
    ASSERT_TRUE(own);
    EXPECT_EQ(own->style->getFilterCount(), 1);
    EXPECT_EQ(own->style->getFilter(0), other);
    EXPECT_EQ(own->style->filter.getValue(), "url(#other)");
}

// Filters created by the built-in blur path get an 'inkscape:uid' tag naming
// the effect that produced them; authored filters stay untagged.
TEST(DrawingFilterTest, BuiltinBlurFilterIsTagged)
{
    if (!Inkscape::Application::exists()) {
        Inkscape::Application::create(false);
    }
    FilteredDrawing d(DUAL_FILTERED_DOC);

    auto item = cast<SPItem>(d.doc->getObjectById("target"));
    ASSERT_TRUE(item);

    const char* blur_uid = "org.linea.filter.builtin.feGaussianBlur";

    auto filter = new_filter_simple_from_item(d.doc.get(), item, "normal", 2.0);
    ASSERT_TRUE(filter);
    EXPECT_EQ(filter->filter_uid, builtin_filter_uid(Filters::NR_FILTER_GAUSSIANBLUR));
    EXPECT_STREQ(filter->getRepr()->attribute("inkscape:uid"), blur_uid);

    auto blur = new_filter_gaussian_blur(d.doc.get(), 2.0, 1.0);
    ASSERT_TRUE(blur);
    EXPECT_EQ(blur->filter_uid, blur_uid);

    // Authored filters parsed from the document stay untagged.
    auto soften = cast<SPFilter>(d.doc->getObjectById("soften"));
    ASSERT_TRUE(soften);
    EXPECT_TRUE(soften->filter_uid.empty());
    EXPECT_EQ(soften->getRepr()->attribute("inkscape:uid"), nullptr);
}

// get_filter_display_info classifies each filter in the list independently:
// a tagged filter's 'inkscape:uid' wins over its primitive structure, while
// untagged filters are recognized by their primitives.
TEST(DrawingFilterTest, FilterDisplayInfoPrefersUid)
{
    if (!Inkscape::Application::exists()) {
        Inkscape::Application::create(false);
    }
    FilteredDrawing d(COMPOUND_FILTER_DOC);

    auto item = cast<SPItem>(d.doc->getObjectById("target"));
    ASSERT_TRUE(item);
    auto mixed = cast<SPFilter>(d.doc->getObjectById("mixed"));
    ASSERT_TRUE(mixed);

    // The authored filter contains a blur but is compound: no blur controls.
    auto info = Linea::FilterShadow::get_filter_display_info(item, mixed);
    EXPECT_EQ(info.filter, mixed);
    EXPECT_FALSE(info.is_gaussian_blur);
    EXPECT_FALSE(info.is_drop_shadow);
    EXPECT_EQ(info.label, "Compound filter");

    // A tagged blur stays classified as blur even after gaining a second
    // primitive — the uid beats the structure.
    auto blur = new_filter_simple_from_item(d.doc.get(), item, "normal", 2.0);
    ASSERT_TRUE(blur);
    filter_add_primitive(blur, Filters::NR_FILTER_OFFSET);
    append_filter_url(item, blur);
    d.doc->ensureUpToDate();

    info = Linea::FilterShadow::get_filter_display_info(item, blur);
    EXPECT_EQ(info.filter, blur);
    EXPECT_TRUE(info.is_gaussian_blur);
    EXPECT_EQ(info.label, "Gaussian Blur");
}

// modify_filter_gaussian_blur_on_filter edits the blur inside the given
// filter element only — other blur-capable filters in the item's list keep
// their stdDeviation.
TEST(DrawingFilterTest, PerFilterBlurEditTargetsThatFilter)
{
    if (!Inkscape::Application::exists()) {
        Inkscape::Application::create(false);
    }
    FilteredDrawing d(DUAL_FILTERED_DOC);

    auto item = cast<SPItem>(d.doc->getObjectById("target"));
    ASSERT_TRUE(item);
    auto soften = cast<SPFilter>(d.doc->getObjectById("soften"));
    ASSERT_TRUE(soften);

    auto blur = new_filter_simple_from_item(d.doc.get(), item, "normal", 2.0);
    ASSERT_TRUE(blur);
    append_filter_url(item, blur);
    d.doc->ensureUpToDate();

    auto target = modify_filter_gaussian_blur_on_filter(d.doc.get(), item, blur, 9.0);
    ASSERT_TRUE(target);

    auto std_dev_of = [](SPFilter* filter) {
        for (auto p = filter->getRepr()->firstChild(); p; p = p->next()) {
            if (std::strcmp("svg:feGaussianBlur", p->name()) == 0) {
                return std::atof(p->attribute("stdDeviation") ? p->attribute("stdDeviation") : "0");
            }
        }
        return -1.0;
    };

    EXPECT_DOUBLE_EQ(std_dev_of(target), 9.0);
    EXPECT_DOUBLE_EQ(std_dev_of(soften), 4.0);
}

// An item whose only filter is compound does not "have a blur": editing the
// item's blur must create a new filter, not rewrite the blur primitive inside
// the authored filter.
TEST(DrawingFilterTest, BlurEditLeavesCompoundFilterUntouched)
{
    if (!Inkscape::Application::exists()) {
        Inkscape::Application::create(false);
    }
    FilteredDrawing d(COMPOUND_FILTER_DOC);

    auto item = cast<SPItem>(d.doc->getObjectById("target"));
    ASSERT_TRUE(item);
    auto mixed = cast<SPFilter>(d.doc->getObjectById("mixed"));
    ASSERT_TRUE(mixed);

    auto filter = modify_filter_gaussian_blur_from_item(d.doc.get(), item, 9.0);
    ASSERT_TRUE(filter);
    EXPECT_NE(filter, mixed);

    // The compound filter is untouched: still two primitives, blur stdDev 4.
    int primitives = 0;
    double stddev = -1;
    for (auto p = mixed->getRepr()->firstChild(); p; p = p->next()) {
        ++primitives;
        if (std::strcmp("svg:feGaussianBlur", p->name()) == 0) {
            stddev = std::atof(p->attribute("stdDeviation"));
        }
    }
    EXPECT_EQ(primitives, 2);
    EXPECT_DOUBLE_EQ(stddev, 4.0);

    // The new filter is a tagged single-primitive blur at the new radius.
    EXPECT_TRUE(filter_is_single_gaussian_blur(filter));
    EXPECT_EQ(filter->filter_uid, builtin_filter_uid(Filters::NR_FILTER_GAUSSIANBLUR));
    EXPECT_DOUBLE_EQ(get_single_gaussian_blur_radius(filter), 9.0);

    // The caller decides whether to attach it; the authored list is unchanged.
    EXPECT_EQ(item->style->getFilterCount(), 1);
    EXPECT_EQ(item->style->getFilter(0), mixed);
}

// Both stages of the filter list must execute in order: the interior is red
// (feComposite ran) and the blur softens that red output (feGaussianBlur ran
// on the first filter's result, not on the black source).
TEST(DrawingFilterTest, DualFilterRendersSequentially)
{
    if (!Inkscape::Application::exists()) {
        Inkscape::Application::create(false);
    }
    FilteredDrawing d(DUAL_FILTERED_DOC);

    const Geom::Rect area(80, 110, 320, 170);
    cairo_surface_t* surface = d.draw(1.0, area);
    const int ox = -static_cast<int>(area.left());
    const int oy = -static_cast<int>(area.top());

    // Interior of the rect (well inside the blur's soft edge): fully red.
    const Geom::IntRect interior = Geom::IntRect::from_xywh(190 + ox, 130 + oy, 20, 20);
    EXPECT_GT(mean_channel(surface, interior, 2), 200)
        << "recolor filter output missing; filter list not applied";
    EXPECT_LT(mean_channel(surface, interior, 0), 40);
    EXPECT_LT(mean_channel(surface, interior, 1), 40);

    // Just outside the rect's left edge (doc x < 100) but inside the blur
    // halo: the softened red edge must appear there. Without the blur stage
    // this window stays white; without the recolor stage it is gray, not red.
    const Geom::IntRect halo = Geom::IntRect::from_xywh(95 + ox, 130 + oy, 5, 20);
    const double halo_r = mean_channel(surface, halo, 2);
    const double halo_g = mean_channel(surface, halo, 1);
    EXPECT_GT(halo_r, halo_g + 30)
        << "blurred red halo missing; second filter not chained (r=" << halo_r << " g=" << halo_g << ")";

    cairo_surface_destroy(surface);
}

// The inner shadow must render as a soft dark rim *inside* the shape edges:
// comp1 = flood OUT (blurred, offset SourceGraphic) leaves flood where the
// shifted silhouette does not reach — a band offset + blur-falloff deep.
// A filter region shrunk to the output's bound (the source box) starves the
// blur: the silhouette fills the surface edge-to-edge, stays sharp, and the
// shadow collapses to a hairline sliver of dx/dy width. SPShape calls
// update_filter_all_regions() on update, so the region must retain margins.
TEST(DrawingFilterTest, InnerShadowRendersInside)
{
    if (!Inkscape::Application::exists()) {
        Inkscape::Application::create(false);
    }
    FilteredDrawing d(INNER_SHADOW_DOC);

    auto item = cast<SPItem>(d.doc->getObjectById("target"));
    ASSERT_TRUE(item);
    auto filter = cast<SPFilter>(d.doc->getObjectById("ishadow"));
    ASSERT_TRUE(filter);

    // What the shape update path writes into the repr: the region must keep
    // margins around the shape, not collapse to its bounds.
    filter->update_filter_region(item);
    const double rx = std::atof(filter->getRepr()->attribute("x"));
    const double rw = std::atof(filter->getRepr()->attribute("width"));
    EXPECT_LT(rx, -0.02) << "filter region lost its left margin";
    EXPECT_GT(rw, 1.05) << "filter region collapsed to the shape width";

    const Geom::Rect area(50, 50, 400, 200);
    cairo_surface_t* surface = d.draw(1.0, area);
    const int ox = -50, oy = -50;
    auto lum = [&](int x, int y) {
        return mean_luminance(surface, Geom::IntRect::from_xywh(x + ox, y + oy, 4, 4));
    };
    const double fill = lum(200, 140); // rect interior, ~183

    // Nothing escapes the shape: atop clips comp1 to the source's alpha.
    EXPECT_GT(lum(60, 60), 250) << "inner shadow leaked outside the shape";

    // Interior is the unshadowed source.
    EXPECT_GT(fill, 175);

    // The rim: darkened well past the offset slivers (dy=2.58, dx=4) — the
    // blurred silhouette's falloff. With a collapsed region these stay ~fill.
    EXPECT_LT(lum(200, 110), fill - 8) << "no inner shadow below top edge";
    EXPECT_LT(lum(110, 140), fill - 8) << "no inner shadow inside left edge";

    // The rim is a gradient, not a slab: near the edge it is darkest, and it
    // fades before mid-shape. Flood is black at 50% opacity, so even the
    // darkest point stays above the fill's half.
    EXPECT_GT(lum(200, 102), 60) << "shadow band looks fully flooded";
    EXPECT_GT(lum(200, 120), lum(200, 106)) << "rim does not fade inward";

    cairo_surface_destroy(surface);
}

} // namespace
} // namespace Inkscape
