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

#include <cstring>
#include <span>

#include <cairo.h>
#include <2geom/int-rect.h>
#include <2geom/transforms.h>

#include "inkscape.h"
#include "document.h"
#include "object/sp-root.h"
#include "display/drawing.h"
#include "display/drawing-context.h"
#include "display/drawing-surface.h"
#include "display/nr-filter-types.h"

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

class FilteredDrawing {
public:
    FilteredDrawing()
    {
        doc = SPDocument::createNewDocFromMem(std::span<const char>(FILTERED_DOC, strlen(FILTERED_DOC)));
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

private:
    std::unique_ptr<SPDocument> doc;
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
    FilteredDrawing d;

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
    FilteredDrawing d;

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

} // namespace
} // namespace Inkscape
