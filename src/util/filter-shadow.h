// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Filter display info: classify the filter attached to an object for
 * presentation purposes (dedicated controls vs generic fallback).
 *
 * Copyright (C) 2026 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef SEEN_UTIL_FILTER_SHADOW_H
#define SEEN_UTIL_FILTER_SHADOW_H

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <glibmm/i18n.h>

#include "colors/color.h"

class SPFilter;
class SPItem;
class SPObject;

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
    double xoffset = 0.0;                       // horizontal offset, in user units
    double yoffset = 0.0;                       // vertical offset, in user units
    Inkscape::Colors::Color color = Inkscape::Colors::Color::black();
    std::string type = "outer";                 // outer | inner | outercut | innercut | shadow
    bool objcolor = false;                      // use the object's own color as the flood source
};

// true if the object's attached filter is a Drop Shadow filter
bool filter_is_drop_shadow(SPObject* object);
// parameters of the object's Drop Shadow filter, or std::nullopt if it has none
std::optional<DropShadowParams> object_query_drop_shadow_filter(SPObject* object);
// edit an existing Drop Shadow filter's parameters, duplicating the filter
// first if it is shared with other items
SPFilter* modify_filter_drop_shadow(SPItem* item, const DropShadowParams& params);

// Last-used Drop Shadow parameters, persisted under the same preference keys
// as the Drop Shadow filter effect (/extensions/org.inkscape.effect.filter.
// ColorDropShadow.*), so this UI and the extension dialog share settings.
DropShadowParams get_drop_shadow_defaults();
void store_drop_shadow_defaults(const DropShadowParams& params);

/// Information about the filter currently attached to an object, for display.
struct FilterDisplayInfo {
    size_t count = 0;
    bool is_gaussian_blur = false;
    bool is_drop_shadow = false;
    double blur_percent = 0.0;
    DropShadowParams drop_shadow;
    std::string label;
};

/// Drop shadow type option ids and their display labels, matching the
/// optiongroup order in the Drop Shadow filter effect.
inline constexpr std::array<std::pair<const char*, const char*>, 5> SHADOW_TYPES = {
    std::pair{"outer", N_("Outer")},           std::pair{"inner", N_("Inner")},
    std::pair{"outercut", N_("Outer cutout")}, std::pair{"innercut", N_("Inner cutout")},
    std::pair{"shadow", N_("Shadow only")},
};

// classify the object's attached filter and resolve its display parameters
FilterDisplayInfo get_filter_display_info(SPObject* object);

} // namespace Linea::FilterShadow

#endif
