// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Rough-edges filter support: parameter extraction and editing for the
 * feTurbulence/feDisplacementMap rough filter.
 *
 * Copyright (C) 2026 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "filter-rough.h"

#include <algorithm>
#include <string_view>
#include <glibmm.h>
#include <glibmm/i18n.h>

#include "document.h"
#include "filter-chemistry.h"
#include "object/sp-filter.h"
#include "object/sp-item.h"
#include "preferences.h"
#include "util/filter-utils.h"
#include "xml/repr.h"

namespace Linea::FilterRough {

/**
 * The primitive sequence of the rough filter — turbulence noise feeding a
 * displacement map applied to the source graphic.
 */
static constexpr const char* ROUGH_STRUCTURE[] = {"svg:feTurbulence", "svg:feDisplacementMap"};

/**
 * Preference key root for the rough filter's parameter defaults — private to
 * this filter, no extension shares it.
 */
#define ROUGH_PREF "/dialogs/filters/rough/"

// The noise generator's rough-edges strength percentage spans displacement
// scales from 0 to 16 user units.
constexpr double ROUGH_MAX_SCALE = 16.0;

bool filter_repr_is_rough(Linea::XML::Node* repr) {
    if (!filter_repr_matches(repr, ROUGH_STRUCTURE) || !repr) {
        return false;
    }

    auto turbulence = repr->firstChild();
    auto displacement = turbulence ? turbulence->next() : nullptr;
    if (!turbulence || !displacement) {
        return false;
    }

    const auto result = turbulence->attribute("result").data();
    const auto in2 = displacement->attribute("in2").data();
    return result && *result && in2 && std::string_view(result) == in2 &&
           displacement->attribute("in") == "SourceGraphic" &&
           displacement->attribute("xChannelSelector") == "R" &&
           displacement->attribute("yChannelSelector") == "G";
}

RoughParams rough_params(SPFilter* filter) {
    RoughParams params;
    if (!filter) return params;

    auto repr = filter->getRepr();
    for (auto p = repr->firstChild(); p; p = p->next()) {
        const auto name = p->name();
        if (name == "svg:feTurbulence") {
            if (auto v = p->attribute("type").data()) {
                params.type = v;
            }
            // baseFrequency is <number-optional-number>; reading the double
            // yields the x frequency.
            if (p->attribute("baseFrequency").data()) {
                params.frequency = p->getAttributeDouble("baseFrequency");
            }
            params.octaves = p->getAttributeInt("numOctaves", params.octaves);
            params.seed = p->getAttributeInt("seed", params.seed);
        } else if (name == "svg:feDisplacementMap") {
            if (p->attribute("scale").data()) {
                params.strength = p->getAttributeDouble("scale") / ROUGH_MAX_SCALE;
            }
        }
    }

    return params;
}

/**
 * Write the rough primitives' attributes inside `repr` from `params`. The
 * repr is expected to hold the rough primitive sequence; the wiring
 * attributes (result names, inputs and channel selectors) are rewritten too,
 * keeping the filter canonical.
 */
static void write_rough_repr(Linea::XML::Node* repr, const RoughParams& params) {
    const double scale = std::max(params.strength, 0.0) * ROUGH_MAX_SCALE;

    for (auto p = repr->firstChild(); p; p = p->next()) {
        const auto name = p->name();
        if (name == "svg:feTurbulence") {
            p->setAttribute("type", params.type.c_str());
            p->setAttributeSvgDouble("baseFrequency", std::max(params.frequency, 0.0));
            p->setAttributeInt("numOctaves", std::max(params.octaves, 1));
            p->setAttributeInt("seed", params.seed);
            p->setAttribute("result", "noise");
        } else if (name == "svg:feDisplacementMap") {
            p->setAttribute("in", "SourceGraphic");
            p->setAttribute("in2", "noise");
            p->setAttributeSvgDouble("scale", scale);
            p->setAttribute("xChannelSelector", "R");
            p->setAttribute("yChannelSelector", "G");
        }
    }
}

SPFilter* new_filter_rough(SPDocument* document, const RoughParams& params) {
    g_return_val_if_fail(document != nullptr, NULL);

    auto filter = new_filter(document);
    if (!filter) return nullptr;

    auto repr = filter->getRepr();
    repr->setAttribute("inkscape:uid", ROUGH_UID);

    // the rough primitive sequence
    Linea::XML::Document* xml_doc = document->getReprDoc();
    for (const char* name : ROUGH_STRUCTURE) {
        auto child = xml_doc->createElement(name);
        repr->appendChild(child);
        Linea::GC::release(child);
    }
    write_rough_repr(repr, params);

    return filter;
}

SPFilter* add_rough_to_item(SPItem* item, const RoughParams& params) {
    if (!item || !item->document) return nullptr;

    auto filter = new_filter_rough(item->document, params);
    if (!filter) return nullptr;

    attach_filter_to_item(item, filter);
    filter->update_filter_region(item);
    return filter;
}

SPFilter* modify_filter_rough(SPItem* item, const RoughParams& params, SPFilter* target) {
    SPFilter* filter = ensure_unshared_filter(
        item, target ? target : find_item_filter(item, ROUGH_UID, filter_repr_is_rough));
    if (!filter) return nullptr;

    write_rough_repr(filter->getRepr(), params);

    filter->update_filter_region(item);
    return filter;
}

RoughParams get_rough_defaults() {
    auto prefs = Linea::Preferences::get();
    RoughParams params;
    params.frequency = prefs->getDouble(ROUGH_PREF "frequency", params.frequency);
    params.octaves = prefs->getInt(ROUGH_PREF "octaves", params.octaves);
    params.strength = prefs->getDouble(ROUGH_PREF "strength", params.strength);
    params.seed = prefs->getInt(ROUGH_PREF "seed", params.seed);
    params.type = prefs->getString(ROUGH_PREF "type", params.type.c_str()).raw();
    return params;
}

void store_rough_defaults(const RoughParams& params) {
    auto prefs = Linea::Preferences::get();
    prefs->setDouble(ROUGH_PREF "frequency", params.frequency);
    prefs->setInt(ROUGH_PREF "octaves", params.octaves);
    prefs->setDouble(ROUGH_PREF "strength", params.strength);
    prefs->setInt(ROUGH_PREF "seed", params.seed);
    prefs->setString(ROUGH_PREF "type", params.type);
}

#undef ROUGH_PREF

const AutoForm::FieldPlan<RoughParams>& rough_plan() {
    using W = AutoForm::WidgetHint;
    static const AutoForm::FieldPlan<RoughParams> plan = {
        {{.id = "frequency",
          .label = _("Edge frequency"),
          .tooltip = _("Higher values create tighter edge variations"),
          .widget = W::SpinScale,
          .min = 0.002,
          .max = 2.0,
          .step = 0.001,
          .digits = 2,
          .factor = 100.0,
          .logarithmic = true},
         &RoughParams::frequency},
        {{.id = "strength",
          .label = _("Strength"),
          .tooltip = _("Displacement strength"),
          .widget = W::SpinScale,
          .max = 1.0,
          .step = 0.01,
          .digits = 0,
          .factor = 100.0,
          .suffix = "%"},
         &RoughParams::strength},
        {{.id = "type",
          .label = _("Edge type"),
          .tooltip = _("Turbulence type"),
          .options = turbulence_noise_type_options()},
         &RoughParams::type},
        {{.id = "octaves",
          .label = _("Detail"),
          .tooltip = _("Higher values add finer edge detail"),
          .widget = W::SpinScale,
          .min = 1.0,
          .max = 5.0,
          .step = 1.0,
          .digits = 0,
          .settingsOnly = true},
         &RoughParams::octaves},
        {{.id = "seed",
          .label = _("Seed"),
          .tooltip = _("Random seed for edge pattern"),
          .max = 99.0,
          .step = 1.0,
          .digits = 0,
          .settingsOnly = true},
         &RoughParams::seed},
    };
    return plan;
}

} // namespace Linea::FilterRough
