// SPDX-License-Identifier: GPL-2.0-or-later
//
// Authors:
//   Michael Kowalski
//
// Copyright (c) 2026 Authors
//

#include "style-utils.h"

#include <functional>
#include "document.h"
#include "io/resource.h"
#include "object/sp-item.h"
#include "object/sp-item-group.h"
#include "object/sp-linear-gradient.h"
#include "object/sp-radial-gradient.h"
#include "object/sp-stop.h"
#include "object/sp-mesh-gradient.h"
#include "object/sp-pattern.h"
#include "object/sp-hatch.h"
#include "object/sp-text.h"
#include "object/sp-flowtext.h"
#include "style-helpers.h"
#include "style-internal.h"
#include "style.h"
#include "style-enums.h"
#include "ui/widget/paint-enums.h"
#include "util/units.h"
#include "preferences.h" //TODO - remove
#include "svg/css-ostringstream.h"

namespace Linea {

// Classify a paint into a PaintProp, examining all paint combinations
// and setting the appropriate mode and associated data.
PaintProp classify_paint(const SPIPaint& paint, double opacity) {
    using namespace Inkscape::UI::Widget;

    PaintProp p;
    if (auto server = paint.isPaintserver() ? paint.href->getObject() : nullptr) {
        p.server = server;

        if (auto grad = cast<SPGradient>(server)) {
            auto vec = grad->getVector();
            // selected stop (if any) for gradients only
            p.selected_stop = cast<SPStop>(const_cast<SPIPaint&>(paint).getTag());
            if (vec && vec->isSwatch()) {
                p.mode   = PaintMode::LegacySwatch;
                p.swatch = vec;
            }
#ifdef WITH_MESH
            else if (auto mg = cast<SPMeshGradient>(server)) {
                p.mode = PaintMode::Mesh;
                p.mesh = mg;
            }
#endif
            else {
                p.mode   = PaintMode::Gradient;
                p.gradient = grad;
            }
        }
        else if (auto pat = cast<SPPattern>(server)) {
            p.mode    = PaintMode::Pattern;
            p.pattern = pat;
        }
        else if (auto hatch = cast<SPHatch>(server)) {
            p.mode  = PaintMode::Hatch;
            p.hatch = hatch;
        }
    }
    else if (paint.isColor() && paint.paintSource == SP_CSS_PAINT_ORIGIN_NORMAL && !paint.isDerived()) {
        if (auto var = paint.cssVarValue()) {
            p.mode = PaintMode::CssSwatch;
            p.css_var_name = Inkscape::Css::parse_css_var(var->raw());
        } else {
            p.mode = PaintMode::Solid;
        }
        p.color = paint.getColor();
        p.color->setOpacity(opacity);
    }
    else if (paint.isDerived()) {
        p.derived_mode = get_inherited_paint_mode(paint);
        p.mode = PaintMode::Derived;
    }
    else if (paint.isNoneSet()) {
        p.mode = PaintMode::None;
    }
    return p;
}

namespace {

// Visit items recursively, invoking fn for each leaf item (no temp allocation).
void visit_items(SPItem* item, StyleQueryFlags flags, const std::function<void(SPItem*)>& fn) {
    if (!item) return;

    bool enter_group = (flags & StyleQueryFlags::EnterGroups) && is<SPGroup>(item);
    bool enter_text  = (flags & StyleQueryFlags::EnterText)
                       && (is<SPText>(item) || is<SPFlowtext>(item));

    if (enter_group || enter_text) {
        for (auto child = item->firstChild(); child; child = child->getNext()) {
            if (auto child_item = cast<SPItem>(child)) {
                visit_items(child_item, flags, fn);
            }
        }
    }
    else {
        fn(item);
    }
}

// Merge one item's style into props.
void merge_item_style(PresentationState& props, SPItem* item) {
    auto style = item->style;
    if (!style) return;

    // --- fill ---
    if (!props.fill.is_mixed()) {
        props.fill.merge(classify_paint(style->fill, style->fill_opacity.as_double()));
    }

    props.fill_opacity.merge(static_cast<double>(style->fill_opacity));
    props.fill_rule.merge(style->fill_rule.computed);

    // --- stroke ---
    if (!props.stroke.is_mixed()) {
        props.stroke.merge(classify_paint(style->stroke, style->stroke_opacity.as_double()));
    }

    props.stroke_opacity.merge(static_cast<double>(style->stroke_opacity));

    // --- stroke-width ---
    {
        bool hairline = style->stroke_extensions.hairline;
        double width = hairline ? 0.0 : style->stroke_width.computed;
        props.stroke_width.merge(StrokeWidthProp{width, hairline});
    }

    props.stroke_linecap.merge(static_cast<int>(style->stroke_linecap.value));
    props.stroke_linejoin.merge(static_cast<int>(style->stroke_linejoin.value));
    props.stroke_miterlimit.merge(style->stroke_miterlimit.value);
    props.hairline.merge(static_cast<bool>(style->stroke_extensions.hairline));

    // --- stroke-dasharray + dashoffset ---
    if (!props.stroke_dash.is_mixed()) {
        StrokeDashProp sd;
        auto [pattern, offset] = getDashFromStyle(style);
        sd.dashes = std::move(pattern);
        sd.offset = offset;
        props.stroke_dash.merge(std::move(sd));
    }

    // --- markers ---
    props.marker_start.merge(style->marker_start.value() ? style->marker_start.value() : "");
    props.marker_mid.merge(style->marker_mid.value()     ? style->marker_mid.value()   : "");
    props.marker_end.merge(style->marker_end.value()     ? style->marker_end.value()   : "");

    // --- paint-order ---
    if (style->paint_order.set) {
        SPIPaintOrder order = style->paint_order;
        props.paint_order.merge(order);
    }

    props.opacity.merge(static_cast<double>(style->opacity));

    // --- blend mode ---
    {
        auto blend = style->mix_blend_mode.set ? style->mix_blend_mode.value : SP_CSS_BLEND_NORMAL;
        props.blend_mode.merge(blend);
    }

    props.visibility.merge(item->isExplicitlyHidden());

    // --- render ---
    props.image_rendering.merge(style->image_rendering.value);
}

} // anonymous namespace

namespace detail {

void query_style_impl(PresentationState& props, SPItem* item, StyleQueryFlags flags) {
    visit_items(item, flags, [&](SPItem* leaf) {
        merge_item_style(props, leaf);
    });
}

} // namespace detail

/**
 * Extract the actual name of the link
 * e.g. get mTriangle from url(#mTriangle).
 * \return Buffer containing the actual name, allocated from GLib;
 * the caller should free the buffer when they no longer need it.
 */
SPObject* getMarkerObj(const char* n, SPDocument* doc) {
    const char* p = n;
    while (*p != '\0' && *p != '#') {
        p++;
    }

    if (*p == '\0' || p[1] == '\0') {
        return nullptr;
    }

    p++;
    int c = 0;
    while (p[c] != '\0' && p[c] != ')') {
        c++;
    }

    if (p[c] == '\0') {
        return nullptr;
    }

    gchar* b = g_strdup(p);
    b[c] = '\0';

    // FIXME: get the document from the object and let the caller pass it in
    SPObject *marker = doc->getObjectById(b);

    g_free(b);
    return marker;
}


/**
 * Get a dash array and offset from the style.
 *
 * Both values are de-scaled by the style's width if needed.
 */
std::pair<std::vector<double>, double> getDashFromStyle(SPStyle* style) {
    auto prefs = Inkscape::Preferences::get();

    std::vector<double> ret;
    size_t len = style->stroke_dasharray.values.size();

    double scaledash = 1.0;
    if (prefs->getBool("/options/dash/scale", true) && style->stroke_width.computed) {
        scaledash = style->stroke_width.computed;
    }

    double offset = style->stroke_dashoffset.value / scaledash;
    for (unsigned i = 0; i < len; i++) {
        ret.push_back(style->stroke_dasharray.values[i].value / scaledash);
    }

    return {std::move(ret), offset};
}

// Load the stock dash patterns shipped in share/dashes/dashes.xml.
// Each <dash> element carries a style attribute whose stroke-dasharray
// becomes one pattern; "none" yields an empty pattern (solid line).
std::vector<std::vector<double>> load_dash_patterns() {
    static std::vector<std::vector<double>> patterns;

    if (!patterns.empty()) {
        return patterns;
    }

    const auto filename = Inkscape::IO::Resource::get_path_string(
        Inkscape::IO::Resource::SYSTEM, Inkscape::IO::Resource::DASHES, "dashes.xml");
    auto doc = sp_repr_read_file(filename.c_str(), nullptr);
    if (!doc) {
        return patterns;
    }

    for (auto dash = doc->root()->firstChild(); dash; dash = dash->next()) {
        if (strcmp(dash->name(), "dash") != 0) {
            continue;
        }
        // SPStyle::read processes the node's "style" attribute, the same
        // attribute readFromPrefs pulled out of the /palette/dashes groups
        SPStyle style;
        style.read(nullptr, dash);
        std::vector<double> pattern;
        for (auto const& v : style.stroke_dasharray.values) {
            pattern.push_back(v.value);
        }
        patterns.emplace_back(std::move(pattern));
    }
    Inkscape::GC::release(doc);
    return patterns;
}

/**
 * Sets a line's dash properties in a CSS style object.
 */
void set_scaled_dash(SPCSSAttr* css, int ndash, const double *dash, double offset, double scale) {
    if (ndash > 0) {
        Inkscape::CSSOStringStream osarray;
        for (int i = 0; i < ndash; i++) {
            osarray << dash[i] * scale;
            if (i < (ndash - 1)) {
                osarray << ",";
            }
        }
        sp_repr_css_set_property(css, "stroke-dasharray", osarray.str().c_str());

        Inkscape::CSSOStringStream osoffset;
        osoffset << offset * scale;
        sp_repr_css_set_property(css, "stroke-dashoffset", osoffset.str().c_str());
    } else {
        sp_repr_css_set_property(css, "stroke-dasharray", "none");
        sp_repr_css_set_property(css, "stroke-dashoffset", nullptr);
    }
}

double calc_scale_line_width(double width_typed, const SPItem* item, const Inkscape::Util::Unit* unit) {
    if (unit->abbr == "%") {
        auto scale = item->i2doc_affine().descrim();;
        double old_w = item->style->stroke_width.computed;
        return (old_w * width_typed / 100) * scale;
    } else if (unit->type == Inkscape::Util::UNIT_TYPE_LINEAR) {
        return Inkscape::Util::Quantity::convert(width_typed, unit, "px");
    }
    return width_typed;
}

} // namespace Inkscape
