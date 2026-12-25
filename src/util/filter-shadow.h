// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Drop shadow filter support: parameter extraction, editing, and the
 * declarative UI plan for the dedicated controls.
 *
 * Copyright (C) 2026 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef SEEN_UTIL_FILTER_SHADOW_H
#define SEEN_UTIL_FILTER_SHADOW_H

#include <array>
#include <cstddef>
#include <string>
#include <utility>
#include <glibmm/i18n.h>

#include "colors/color.h"
#include "util/auto-form.h"

class SPFilter;
class SPItem;
class SPObject;

namespace Linea::XML {
class Node;
}

namespace Linea::FilterShadow {

/* Drop shadow
 *
 * Parameters mirror the inputs of the Drop Shadow filter effect
 * (org.inkscape.effect.filter.ColorDropShadow, see extension/internal/
 * filter/shadows.h): blur radius, x/y offsets, shadow color + opacity,
 * composite mode and the "use object's color" flag.
 */
struct DropShadowParams {
    double blur = 0.0;                          // blur radius, in user units
    std::pair<double, double> offset{0.0, 0.0}; // x/y offset, in user units
    Linea::Colors::Color color = Linea::Colors::Color::black();
    std::string type = "outer"; // outer | inner | outercut | innercut | shadow
    bool customColor = true;    // false = use the object's own color as the flood source
};

// does the filter repr consist of exactly the drop shadow primitive sequence?
bool filter_repr_is_drop_shadow(Linea::XML::Node* repr);

// decode a drop shadow filter's parameters
DropShadowParams drop_shadow_params(SPItem* item, SPFilter* shadow_filter);

// edit an existing Drop Shadow filter's parameters, duplicating the filter
// first if it is shared with other items; when `target` is null the item's
// Drop Shadow filter is located by uid, then by structure
SPFilter* modify_filter_drop_shadow(
    SPItem* item, const DropShadowParams& params, SPFilter* target = nullptr);

// Last-used Drop Shadow parameters, persisted under the same preference keys
// as the Drop Shadow filter effect (/extensions/org.inkscape.effect.filter.
// ColorDropShadow.*), so this UI and the extension dialog share settings.
DropShadowParams get_drop_shadow_defaults();
void store_drop_shadow_defaults(const DropShadowParams& params);

/// Declarative field plan for generating the Drop Shadow parameters UI
/// (util/auto-form.h). Declaration order is grid order.
const AutoForm::FieldPlan<DropShadowParams>& drop_shadow_plan();

/// 'inkscape:uid' stamped on filters produced by the Drop Shadow filter
/// effect; also that effect's extension id.
inline constexpr char DROP_SHADOW_UID[] = "org.inkscape.effect.filter.ColorDropShadow";

/// Drop shadow type option ids and their display labels, matching the
/// optiongroup order in the Drop Shadow filter effect.
inline constexpr std::array<std::pair<const char*, const char*>, 5> SHADOW_TYPES = {
    std::pair{"outer", N_("Outer")},           std::pair{"inner", N_("Inner")},
    std::pair{"outercut", N_("Outer cutout")}, std::pair{"innercut", N_("Inner cutout")},
    std::pair{"shadow", N_("Shadow only")},
};

} // namespace Linea::FilterShadow

#endif
