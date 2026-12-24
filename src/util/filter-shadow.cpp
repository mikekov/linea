// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Filter display info: classify the filter attached to an object for
 * presentation purposes (dedicated controls vs generic fallback).
 *
 * Copyright (C) 2026 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "filter-shadow.h"

#include <cmath>
#include <cstring>
#include <vector>
#include <glibmm.h>

#include "document.h"
#include "extension/db.h"
#include "extension/extension.h"
#include "filter-chemistry.h"
#include "filter-enums.h"
#include "filter-utils.h"
#include "object/filters/gaussian-blur.h"
#include "object/sp-defs.h"
#include "object/sp-filter.h"
#include "object/sp-item.h"
#include "preferences.h"
#include "style.h"
#include "util/cast.h"

namespace Linea::FilterShadow {

/**
 * Preference key root shared with the Drop Shadow filter effect's parameter
 * storage (InxParameter::pref_name()).
 */
#define DROP_SHADOW_PREF "/extensions/org.inkscape.effect.filter.ColorDropShadow."

/**
 * The primitive sequence ColorizableDropShadow::get_filter_text generates —
 * used to recognise the filter structurally rather than by its user-editable
 * inkscape:label.
 */
static constexpr const char* DROP_SHADOW_STRUCTURE[] = {
    "svg:feFlood", "svg:feGaussianBlur", "svg:feOffset", "svg:feComposite", "svg:feComposite"};

/**
 * Count how many times the filter is used by the styles of o and its
 * descendants
 */
static guint count_filter_hrefs(SPObject* o, SPFilter* filter) {
    if (!o) {
        return 1;
    }

    guint i = 0;

    SPStyle* style = o->style;
    if (style && style->filter.set) {
        for (auto f : style->filters()) {
            if (f == filter) {
                i++;
            }
        }
    }

    for (auto& child : o->children) {
        i += count_filter_hrefs(&child, filter);
    }

    return i;
}

/**
 * If the item's filter is referenced by other objects as well, duplicate it
 * so that editing it does not affect those other objects. Returns the filter
 * the item actually ends up using (the original or the duplicate), or
 * nullptr if the item has no filter.
 */
static SPFilter* ensure_unshared_filter(SPItem* item, SPFilter* filter) {
    if (!filter) {
        return nullptr;
    }

    // If there are more users for this filter, duplicate it
    if (filter->hrefcount > count_filter_hrefs(item, filter)) {
        Inkscape::XML::Document* xml_doc = item->document->getReprDoc();
        Inkscape::XML::Node* repr = filter->getRepr()->duplicate(xml_doc);
        SPDefs* defs = item->document->getDefs();
        defs->appendChild(repr);

        auto new_filter = cast<SPFilter>(item->document->getObjectByRepr(repr));
        Inkscape::GC::release(repr);

        // Re-point only this item's reference at the duplicate, keeping the
        // rest of its filter list and other users of the filter intact.
        replace_filter_url(item, filter, new_filter);
        filter = new_filter;
    }

    return filter;
}

static bool filter_repr_is_drop_shadow(Inkscape::XML::Node* repr) {
    if (!repr) return false;

    size_t i = 0;
    for (auto p = repr->firstChild(); p; p = p->next()) {
        const char* name = p->name();
        if (!name) continue;
        if (i >= std::size(DROP_SHADOW_STRUCTURE) ||
            strcmp(name, DROP_SHADOW_STRUCTURE[i]) != 0)
            return false;
        ++i;
    }
    return i == std::size(DROP_SHADOW_STRUCTURE);
}

/**
 * Find the item's drop shadow filter, or nullptr. A filter carrying the Drop
 * Shadow effect's 'inkscape:uid' wins; untagged filters are matched by their
 * primitive structure.
 */
static SPFilter* get_drop_shadow_filter(SPItem* item) {
    if (!item || !item->style || !item->style->filter.set) return nullptr;

    SPFilter* structural = nullptr;
    for (auto filter : item->style->filters()) {
        if (filter->filter_uid == DROP_SHADOW_UID) {
            return filter;
        }
        if (!structural && filter_repr_is_drop_shadow(filter->getRepr())) {
            structural = filter;
        }
    }
    return structural;
}

static DropShadowParams drop_shadow_params(SPItem* item, SPFilter* shadow_filter) {
    double expansion = item->i2dt_affine().descrim();
    if (expansion == 0) {
        expansion = 1.0;
    }

    DropShadowParams params;
    std::vector<Inkscape::XML::Node*> composites;
    const char* flood_result = "flood";

    auto repr = shadow_filter->getRepr();
    for (auto p = repr->firstChild(); p; p = p->next()) {
        const char* name = p->name();
        if (strcmp(name, "svg:feGaussianBlur") == 0) {
            if (auto v = p->attribute("stdDeviation").data()) {
                params.blur = g_ascii_strtod(v, nullptr) * expansion;
            }
        } else if (strcmp(name, "svg:feOffset") == 0) {
            if (auto v = p->attribute("dx").data()) {
                params.offset.first = g_ascii_strtod(v, nullptr) * expansion;
            }
            if (auto v = p->attribute("dy").data()) {
                params.offset.second = g_ascii_strtod(v, nullptr) * expansion;
            }
        } else if (strcmp(name, "svg:feFlood") == 0) {
            if (auto v = p->attribute("result").data()) {
                flood_result = v;
            }
            if (auto v = p->attribute("flood-color").data()) {
                if (auto color = Inkscape::Colors::Color::parse(v)) {
                    params.color = *color;
                }
            }
            if (auto v = p->attribute("flood-opacity").data()) {
                params.color.setOpacity(g_ascii_strtod(v, nullptr));
            }
        } else if (strcmp(name, "svg:feComposite") == 0) {
            composites.push_back(p);
        }
    }

    // Decode the shadow type and the "use object's color" flag from the
    // composite wiring, mirroring the option mapping in
    // ColorizableDropShadow::get_filter_text().
    if (composites.size() == 2) {
        const char* comp2op = composites[1]->attribute("operator").data();
        const char* comp2in2 = composites[1]->attribute("in2").data();
        if (comp2op && comp2in2) {
            if (strcmp(comp2op, "over") == 0) {
                params.type = "outer";
            } else if (strcmp(comp2op, "out") == 0) {
                params.type = "outercut";
            } else if (strcmp(comp2op, "in") == 0) {
                params.type = "innercut";
            } else if (strcmp(comp2op, "atop") == 0) {
                params.type = strcmp(comp2in2, "comp1") == 0 ? "shadow" : "inner";
            }
        }
        // "Use object's color" is encoded by which image supplies the
        // shadow's colors: the flood fill (custom color) or the offset
        // source graphic. For innercut shadows the distinction moves to
        // comp2's input order instead — see
        // ColorizableDropShadow::get_filter_text().
        if (params.type == "innercut") {
            const char* comp2in1 = composites[1]->attribute("in").data();
            if (comp2in1 && strcmp(comp2in1, "SourceGraphic") == 0) {
                params.customColor = false;
            }
        } else if (const char* comp1in1 = composites[0]->attribute("in").data()) {
            if (strcmp(comp1in1, flood_result) != 0) {
                params.customColor = false;
            }
        }
    }

    return params;
}

SPFilter*
modify_filter_drop_shadow(SPItem* item, const DropShadowParams& params, SPFilter* target) {
    SPFilter* filter =
        ensure_unshared_filter(item, target ? target : get_drop_shadow_filter(item));
    if (!filter) return nullptr;

    double expansion = item->i2dt_affine().descrim();
    if (expansion == 0) {
        expansion = 1.0;
    }

    // Resolve the composite wiring for the requested shadow type, mirroring
    // the option mapping in ColorizableDropShadow::get_filter_text().
    const char* comp1op;
    const char* comp1in1 = "flood";
    const char* comp1in2 = "offset";
    const char* comp2op;
    const char* comp2in1;
    const char* comp2in2;
    bool objcolor = !params.customColor;

    if (params.type == "inner") {
        comp1op = "out";
        comp2op = "atop";
        comp2in1 = "comp1";
        comp2in2 = "SourceGraphic";
    } else if (params.type == "outercut") {
        comp1op = "in";
        comp2op = "out";
        comp2in1 = "comp1";
        comp2in2 = "SourceGraphic";
    } else if (params.type == "innercut") {
        comp1op = "out";
        comp2op = "in";
        comp2in1 = "comp1";
        comp2in2 = "SourceGraphic";
        if (objcolor) {
            std::swap(comp2in1, comp2in2);
            objcolor = false; // don't swap comp1 inputs later
        }
    } else if (params.type == "shadow") {
        comp1op = "in";
        comp2op = "atop";
        comp2in1 = "comp1";
        comp2in2 = "comp1";
    } else { // outer
        comp1op = "in";
        comp2op = "over";
        comp2in1 = "SourceGraphic";
        comp2in2 = "comp1";
    }
    if (objcolor) {
        std::swap(comp1in1, comp1in2);
    }

    int composite_index = 0;
    auto repr = filter->getRepr();
    for (auto p = repr->firstChild(); p; p = p->next()) {
        const char* name = p->name();
        if (strcmp(name, "svg:feGaussianBlur") == 0) {
            p->setAttributeSvgDouble("stdDeviation", params.blur / expansion);
        } else if (strcmp(name, "svg:feOffset") == 0) {
            p->setAttributeSvgDouble("dx", params.offset.first / expansion);
            p->setAttributeSvgDouble("dy", params.offset.second / expansion);
        } else if (strcmp(name, "svg:feFlood") == 0) {
            p->setAttribute("flood-color", params.color.toString(false).c_str());
            p->setAttributeSvgDouble("flood-opacity", params.color.getOpacity());
        } else if (strcmp(name, "svg:feComposite") == 0) {
            if (composite_index == 0) {
                p->setAttribute("operator", comp1op);
                p->setAttribute("in", comp1in1);
                p->setAttribute("in2", comp1in2);
            } else if (composite_index == 1) {
                p->setAttribute("operator", comp2op);
                p->setAttribute("in", comp2in1);
                p->setAttribute("in2", comp2in2);
            }
            ++composite_index;
        }
    }

    filter->update_filter_region(item);
    return filter;
}

DropShadowParams get_drop_shadow_defaults() {
    auto prefs = Inkscape::Preferences::get();
    DropShadowParams params;
    params.blur = prefs->getDouble(DROP_SHADOW_PREF "blur", 3.0);
    params.offset.first = prefs->getDouble(DROP_SHADOW_PREF "xoffset", 6.0);
    params.offset.second = prefs->getDouble(DROP_SHADOW_PREF "yoffset", 6.0);
    params.color = prefs->getColor(DROP_SHADOW_PREF "color", "#0000007f");
    params.type = prefs->getString(DROP_SHADOW_PREF "type", "outer").raw();
    params.customColor = !prefs->getBool(DROP_SHADOW_PREF "objcolor", false);
    return params;
}

void store_drop_shadow_defaults(const DropShadowParams& params) {
    auto prefs = Inkscape::Preferences::get();
    prefs->setDouble(DROP_SHADOW_PREF "blur", params.blur);
    prefs->setDouble(DROP_SHADOW_PREF "xoffset", params.offset.first);
    prefs->setDouble(DROP_SHADOW_PREF "yoffset", params.offset.second);
    prefs->setColor(DROP_SHADOW_PREF "color", params.color);
    prefs->setString(DROP_SHADOW_PREF "type", params.type);
    prefs->setBool(DROP_SHADOW_PREF "objcolor", !params.customColor);
}

#undef DROP_SHADOW_PREF

const AutoForm::FieldPlan<DropShadowParams>& drop_shadow_plan() {
    using W = AutoForm::WidgetHint;
    // Shadow type options for the form's radio toggle — same ids and option
    // order as SHADOW_TYPES / the Drop Shadow effect's optiongroup. Function-
    // local statics initialize on first call, after gettext is bound, so _()
    // here translates at definition instead of deferring to build().
    static const AutoForm::EnumOption SHADOW_TYPE_OPTIONS[] = {
        {"outer", _("Outer"), "filter-shadow-outer"},
        {"inner", _("Inner"), "filter-shadow-inner"},
        {"outercut", _("Outer cutout"), "filter-cutout-outer"},
        {"innercut", _("Inner cutout"), "filter-cutout-inner"},
        {"shadow", _("Shadow only"), "filter-shadow-only"},
    };
    static const AutoForm::FieldPlan<DropShadowParams> plan = {
        {{.id = "type",
          .tooltip = _("Shadow type"),
          .widget = W::RadioToggle,
          .layout = AutoForm::LayoutHint::Wide,
          .options = SHADOW_TYPE_OPTIONS},
         &DropShadowParams::type},
        {{.id = "blur",
          .label = _("Blur radius"),
          .tooltip = _("Shadow blur radius"),
          .widget = W::SpinScale,
          .max = 200.0,
          .step = 0.1,
          .digits = 1,
          //   .suffix = "px",
          .logarithmic = true},
         &DropShadowParams::blur},
        {{.id = "offset",
          .tooltip = _("Shadow offset"),
          .min = -1000.0,
          .max = 1000.0,
          .digits = 1,
          .prefix = _("X"),
          .prefix2 = _("Y")},
         &DropShadowParams::offset},
        {{.id = "customColor",
          .label = _("Color"),
          .tooltip = _("Use custom color"),
          .widget = W::CheckBox,
          .suffix = _("Custom")},
         &DropShadowParams::customColor},
        {{.id = "color",
          .tooltip = _("Shadow color"),
          .widget = W::ColorButton,
          .enabledIf = {"customColor", true}},
         &DropShadowParams::color},
    };
    return plan;
}

// Matches the BLUR_MULTIPLIER used by modify_filter_gaussian_blur_amount in
// filter-chemistry.cpp.
constexpr double BLUR_MULTIPLIER = 4.0;

// Radius of the first gaussian blur primitive inside `filter`, in desktop
// units (scaled by the item's transform expansion).
static std::optional<double> blur_radius(SPItem* item, SPFilter* filter) {
    for (auto& child : filter->children) {
        if (auto blur = cast<SPGaussianBlur>(&child)) {
            double radius =
                blur->get_std_deviation().getNumber() * item->i2dt_affine().descrim();
            if (!std::isnan(radius)) {
                return radius;
            }
        }
    }
    return {};
}

// Blur strength as a percentage of the item's bounding-box perimeter, the
// same scale modify_filter_gaussian_blur_amount writes.
static double blur_percent(SPItem* item, SPFilter* filter) {
    auto radius = blur_radius(item, filter);
    auto bbox = item->desktopGeometricBounds();
    if (!radius || !bbox) return 0.0;

    double perimeter = bbox->dimensions()[Geom::X] + bbox->dimensions()[Geom::Y];
    if (perimeter <= 0) return 0.0;

    return std::sqrt(*radius * BLUR_MULTIPLIER / perimeter) * 100.0;
}

FilterDisplayInfo get_filter_display_info(SPItem* item, SPFilter* filter) {
    FilterDisplayInfo info;
    info.filter = filter;

    const auto& uid = filter->filter_uid;
    if (!uid.empty()) {
        if (uid == builtin_filter_uid(Inkscape::Filters::NR_FILTER_GAUSSIANBLUR)) {
            info.is_gaussian_blur = true;
            info.blur_percent = blur_percent(item, filter);
            info.label =
                _(FPConverter.get_label(Inkscape::Filters::NR_FILTER_GAUSSIANBLUR).c_str());
        } else if (uid == DROP_SHADOW_UID) {
            info.is_drop_shadow = true;
            info.drop_shadow = drop_shadow_params(item, filter);
            info.label = _("Shadow");
        } else {
            // Another tagged effect: name it via the extension registry,
            // falling back to its own label and then the raw uid.
            if (auto ext = Inkscape::Extension::db.get(uid.c_str())) {
                if (auto name = ext->get_name()) {
                    info.label = name;
                }
            }
            if (info.label.empty()) {
                if (auto label = filter->getRepr()->attribute("inkscape:label").data()) {
                    info.label = label;
                } else {
                    info.label = uid;
                }
            }
        }
        return info;
    }

    // Untagged filters are recognized structurally.
    auto repr = filter->getRepr();
    if (filter_repr_is_drop_shadow(repr)) {
        info.is_drop_shadow = true;
        info.drop_shadow = drop_shadow_params(item, filter);
        info.label = _("Shadow");
        return info;
    }

    size_t primitives = 0;
    SPFilterPrimitive* only = nullptr;
    for (auto& child : filter->children) {
        if (auto p = cast<SPFilterPrimitive>(&child)) {
            ++primitives;
            only = p;
        }
    }
    if (primitives == 1 && only && only->getRepr()) {
        auto id = FPConverter.get_id_from_key(only->getRepr()->name());
        info.label = _(FPConverter.get_label(id).c_str());
        if (id == Inkscape::Filters::NR_FILTER_GAUSSIANBLUR) {
            info.is_gaussian_blur = true;
            info.blur_percent = blur_percent(item, filter);
        }
    } else if (primitives > 1) {
        info.label = _("Compound filter");
    } else if (auto label = repr->attribute("inkscape:label").data()) {
        info.label = label;
    } else {
        info.label = _("Filter");
    }

    return info;
}

} // namespace Linea::FilterShadow
