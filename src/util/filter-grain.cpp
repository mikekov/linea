// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Grain/noise filter support: parameter extraction and editing for the
 * feTurbulence-based grain filter.
 *
 * Copyright (C) 2026 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "filter-grain.h"

#include <algorithm>
#include <cstring>
#include <glibmm.h>
#include <glibmm/i18n.h>

#include "document.h"
#include "filter-chemistry.h"
#include "object/sp-defs.h"
#include "object/sp-filter.h"
#include "object/sp-item.h"
#include "preferences.h"
#include "style.h"
#include "util/cast.h"
#include "util/filter-utils.h"
#include "xml/repr.h"

namespace Linea::FilterGrain {

/**
 * The primitive sequence of the grain filter — noise, desaturation, overlay
 * blend, clip to source, arithmetic mix with the source.
 */
static constexpr const char* GRAIN_STRUCTURE[] = {
    "svg:feTurbulence", "svg:feColorMatrix", "svg:feBlend", "svg:feComposite",
    "svg:feComposite"};

/**
 * The desaturation matrix turning the turbulence noise into gray noise while
 * keeping its alpha — fixed wiring shared by grain filters.
 */
/**
 * Preference key root for the grain filter's parameter defaults — private to
 * this filter, no extension shares it.
 */
#define GRAIN_PREF "/dialogs/filters/grain/"

static constexpr const char* GRAIN_GRAY_VALUES =
    "0.33 0.33 0.33 0 0 0.33 0.33 0.33 0 0 0.33 0.33 0.33 0 0 0 0 0 0 1";

bool filter_repr_is_grain(Linea::XML::Node* repr) {
    return filter_repr_matches(repr, GRAIN_STRUCTURE);
}

/**
 * Find the item's grain filter, or nullptr. A filter carrying the grain
 * filter's 'inkscape:uid' wins; untagged filters are matched by their
 * primitive structure.
 */
static SPFilter* get_grain_filter(SPItem* item) {
    if (!item || !item->style || !item->style->filter.set) return nullptr;

    SPFilter* structural = nullptr;
    for (auto filter : item->style->filters()) {
        if (filter->filter_uid == GRAIN_UID) {
            return filter;
        }
        if (!structural && filter_repr_is_grain(filter->getRepr())) {
            structural = filter;
        }
    }
    return structural;
}

GrainParams grain_params(SPFilter* filter) {
    GrainParams params;
    if (!filter) return params;

    auto repr = filter->getRepr();
    for (auto p = repr->firstChild(); p; p = p->next()) {
        const char* name = p->name();
        if (strcmp(name, "svg:feTurbulence") == 0) {
            if (auto v = p->attribute("type").data()) {
                params.type = v;
            }
            // baseFrequency is <number-optional-number>; reading the double
            // yields the x frequency.
            if (p->attribute("baseFrequency").data()) {
                params.frequency = p->getAttributeDouble("baseFrequency");
            }
            params.octaves = p->getAttributeInt("numOctaves", params.octaves);
        } else if (strcmp(name, "svg:feComposite") == 0) {
            // The grain mix lives in the arithmetic composite: k2 scales the
            // clipped noise, k3 the source graphic.
            if (auto op = p->attribute("operator").data();
                op && strcmp(op, "arithmetic") == 0) {
                params.strength = p->getAttributeDouble("k2", params.strength);
            }
        }
    }

    return params;
}

/**
 * Write the grain primitives' attributes inside `repr` from `params`. The
 * repr is expected to hold the grain primitive sequence; the wiring
 * attributes (result names, inputs, operators) are rewritten too, keeping
 * the filter canonical. Noise-source attributes not covered by GrainParams
 * (seed, stitchTiles) are left untouched.
 */
static void write_grain_repr(Linea::XML::Node* repr, const GrainParams& params) {
    // The arithmetic composite's k2 scales the clipped noise, k3 the source
    // graphic — together they make up the strength percentage.
    const double strength = std::clamp(params.strength, 0.0, 1.0);

    int composite_index = 0;
    for (auto p = repr->firstChild(); p; p = p->next()) {
        const char* name = p->name();
        if (strcmp(name, "svg:feTurbulence") == 0) {
            p->setAttribute("type", params.type.c_str());
            p->setAttributeSvgDouble("baseFrequency", params.frequency);
            p->setAttribute("numOctaves", std::to_string(std::max(params.octaves, 1)).c_str());
        } else if (strcmp(name, "svg:feColorMatrix") == 0) {
            p->setAttribute("in", "noise");
            p->setAttribute("type", "matrix");
            p->setAttribute("values", GRAIN_GRAY_VALUES);
            p->setAttribute("result", "gray");
        } else if (strcmp(name, "svg:feBlend") == 0) {
            p->setAttribute("in", "SourceGraphic");
            p->setAttribute("in2", "gray");
            p->setAttribute("mode", "overlay");
            p->setAttribute("result", "blend");
        } else if (strcmp(name, "svg:feComposite") == 0) {
            if (composite_index == 0) {
                p->setAttribute("in", "blend");
                p->setAttribute("in2", "SourceGraphic");
                p->setAttribute("operator", "in");
                p->setAttribute("result", "inside");
            } else if (composite_index == 1) {
                p->setAttribute("in", "inside");
                p->setAttribute("in2", "SourceGraphic");
                p->setAttribute("operator", "arithmetic");
                p->setAttributeSvgDouble("k1", 0.0);
                p->setAttributeSvgDouble("k2", strength);
                p->setAttributeSvgDouble("k3", 1.0 - strength);
                p->setAttributeSvgDouble("k4", 0.0);
            }
            ++composite_index;
        }
    }
}

SPFilter* new_filter_grain(SPDocument* document, const GrainParams& params) {
    g_return_val_if_fail(document != nullptr, NULL);

    SPDefs* defs = document->getDefs();
    Linea::XML::Document* xml_doc = document->getReprDoc();

    // create a new filter
    Linea::XML::Node* repr = xml_doc->createElement("svg:filter");
    repr->setAttribute("inkscape:uid", GRAIN_UID);

    /* Inkscape now supports both sRGB and linear color-interpolation-filters.
     * But, for the moment, keep sRGB as default value for new filters.
     * historically set to sRGB and doesn't require conversion between
     * filter cairo surfaces and other types of cairo surfaces. lp:1127103 */
    SPCSSAttr* css = sp_repr_css_attr_new();
    sp_repr_css_set_property(css, "color-interpolation-filters", "sRGB");
    sp_repr_css_change(repr, css, "style");
    sp_repr_css_attr_unref(css);

    // the grain primitive sequence
    for (const char* name : GRAIN_STRUCTURE) {
        auto child = xml_doc->createElement(name);
        repr->appendChild(child);
        Linea::GC::release(child);
    }
    write_grain_repr(repr, params);

    // noise source defaults shared by generated grain filters
    auto turbulence = repr->firstChild();
    turbulence->setAttribute("seed", "27");
    turbulence->setAttribute("stitchTiles", "stitch");

    // Append the new filter node to defs
    defs->appendChild(repr);
    Linea::GC::release(repr);

    return cast<SPFilter>(document->getObjectByRepr(repr));
}

SPFilter* add_grain_to_item(SPItem* item, const GrainParams& params) {
    if (!item || !item->document) return nullptr;

    auto filter = new_filter_grain(item->document, params);
    if (!filter) return nullptr;

    append_filter_url(item, filter);
    item->updateRepr(SP_OBJECT_MODIFIED_FLAG | SP_OBJECT_STYLE_MODIFIED_FLAG);
    filter->update_filter_region(item);
    return filter;
}

SPFilter* modify_filter_grain(SPItem* item, const GrainParams& params, SPFilter* target) {
    SPFilter* filter = ensure_unshared_filter(item, target ? target : get_grain_filter(item));
    if (!filter) return nullptr;

    write_grain_repr(filter->getRepr(), params);

    filter->update_filter_region(item);
    return filter;
}

GrainParams get_grain_defaults() {
    auto prefs = Linea::Preferences::get();
    GrainParams params;
    params.frequency = prefs->getDouble(GRAIN_PREF "frequency", params.frequency);
    params.octaves = prefs->getInt(GRAIN_PREF "octaves", params.octaves);
    params.strength = prefs->getDouble(GRAIN_PREF "strength", params.strength);
    params.type = prefs->getString(GRAIN_PREF "type", params.type.c_str()).raw();
    return params;
}

void store_grain_defaults(const GrainParams& params) {
    auto prefs = Linea::Preferences::get();
    prefs->setDouble(GRAIN_PREF "frequency", params.frequency);
    prefs->setInt(GRAIN_PREF "octaves", params.octaves);
    prefs->setDouble(GRAIN_PREF "strength", params.strength);
    prefs->setString(GRAIN_PREF "type", params.type);
}

#undef GRAIN_PREF

const AutoForm::FieldPlan<GrainParams>& grain_plan() {
    using W = AutoForm::WidgetHint;
    // The two feTurbulence 'type' values, labeled as in the SVG noise filter
    // generator.
    static const AutoForm::EnumOption NOISE_TYPE_OPTIONS[] = {
        {"fractalNoise", _("Soft")},
        {"turbulence", _("Sharp")},
    };
    static const AutoForm::FieldPlan<GrainParams> plan = {
        {{.id = "frequency",
          .label = _("Grain size"),
          .tooltip = _("Noise frequency"),
          .widget = W::SpinScale,
          .min = 0.0,
          .max = 10.0, // arbitrary - there is no limit
          .step = 0.1,
          .digits = 2,
          .logarithmic = true},
         &GrainParams::frequency},
        {{.id = "strength",
          .label = _("Strength"),
          .tooltip = _("Grain mix strength"),
          .widget = W::SpinScale,
          .max = 1.0,
          .step = 0.01,
          .digits = 0,
          .factor = 100.0,
          .suffix = "%"},
         &GrainParams::strength},
        {{.id = "type",
          .label = _("Grain type"),
          .tooltip = _("Turbulence noise type"),
          .options = NOISE_TYPE_OPTIONS},
         &GrainParams::type},
        // {{.id = "octaves",
        //   .label = _("Detail"),
        //   .tooltip = _("Number of noise octaves"),
        //   .min = 1.0,
        //   .max = 10.0,
        //   .step = 1.0,
        //   .digits = 0},
        //  &GrainParams::octaves},
    };
    return plan;
}

} // namespace Linea::FilterGrain
