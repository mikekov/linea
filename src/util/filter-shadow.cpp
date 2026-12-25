// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Drop shadow filter support: parameter extraction, editing, and the
 * declarative UI plan for the dedicated controls.
 *
 * Copyright (C) 2026 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "filter-shadow.h"

#include <cstring>
#include <vector>
#include <glibmm.h>

#include "filter-chemistry.h"
#include "filter-utils.h"
#include "object/sp-filter.h"
#include "object/sp-item.h"
#include "preferences.h"
#include "style.h"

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

bool filter_repr_is_drop_shadow(Linea::XML::Node* repr) {
    return filter_repr_matches(repr, DROP_SHADOW_STRUCTURE);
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

DropShadowParams drop_shadow_params(SPItem* item, SPFilter* shadow_filter) {
    double expansion = item->i2dt_affine().descrim();
    if (expansion == 0) {
        expansion = 1.0;
    }

    DropShadowParams params;
    std::vector<Linea::XML::Node*> composites;
    const char* flood_result = "flood";

    auto repr = shadow_filter->getRepr();
    for (auto p = repr->firstChild(); p; p = p->next()) {
        const char* name = p->name();
        if (strcmp(name, "svg:feGaussianBlur") == 0) {
            // stdDeviation is <number-optional-number>; reading the double
            // yields the x deviation.
            if (p->attribute("stdDeviation").data()) {
                params.blur = p->getAttributeDouble("stdDeviation") * expansion;
            }
        } else if (strcmp(name, "svg:feOffset") == 0) {
            if (p->attribute("dx").data()) {
                params.offset.first = p->getAttributeDouble("dx") * expansion;
            }
            if (p->attribute("dy").data()) {
                params.offset.second = p->getAttributeDouble("dy") * expansion;
            }
        } else if (strcmp(name, "svg:feFlood") == 0) {
            if (auto v = p->attribute("result").data()) {
                flood_result = v;
            }
            if (auto v = p->attribute("flood-color").data()) {
                if (auto color = Linea::Colors::Color::parse(v)) {
                    params.color = *color;
                }
            }
            if (auto v = p->attribute("flood-opacity").data()) {
                params.color.setOpacity(p->getAttributeDouble("flood-opacity"));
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
    auto prefs = Linea::Preferences::get();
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
    auto prefs = Linea::Preferences::get();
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
          .tooltip = _("Use custom color or object's color"),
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

} // namespace Linea::FilterShadow
