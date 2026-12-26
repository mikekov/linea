// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Rough-edges filter support: parameter extraction and editing for the
 * feTurbulence/feDisplacementMap rough filter.
 *
 * Copyright (C) 2026 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef SEEN_UTIL_FILTER_ROUGH_H
#define SEEN_UTIL_FILTER_ROUGH_H

#include <string>

#include "util/auto-form.h"

class SPDocument;
class SPFilter;
class SPItem;

namespace Linea::XML {
class Node;
}

namespace Linea::FilterRough {

/* Rough filter
 *
 * feTurbulence noise displacing the source graphic through feDisplacementMap —
 * the structure produced by SVG noise filter generators:
 *
 *   <filter x="-10%" y="-10%" width="120%" height="120%">
 *     <feTurbulence type="turbulence" baseFrequency="0.048" numOctaves="2"
 *                   seed="4" result="noise"/>
 *     <feDisplacementMap in="SourceGraphic" in2="noise" scale="5.6"
 *                        xChannelSelector="R" yChannelSelector="G"/>
 *   </filter>
 *
 * The displacement scale is derived from the normalized strength: 100% is
 * 16 user units, matching the rough-edges preset in the noise generator.
 */
struct RoughParams {
    double frequency = 0.040;       // feTurbulence baseFrequency
    int octaves = 3;                // feTurbulence numOctaves
    double strength = 0.40;         // displacement strength, 0.0-1.0 (scale = strength * 16)
    int seed = 1;                   // feTurbulence seed
    std::string type = "turbulence"; // feTurbulence type: fractalNoise | turbulence
};

// does the filter repr consist of exactly the rough primitive sequence?
bool filter_repr_is_rough(Linea::XML::Node* repr);

// decode a rough filter's parameters
RoughParams rough_params(SPFilter* filter);

// create a new rough filter with the given parameters (not yet attached to
// any item)
SPFilter* new_filter_rough(SPDocument* document, const RoughParams& params);

// create a rough filter with the given parameters and attach it to the item
SPFilter* add_rough_to_item(SPItem* item, const RoughParams& params = {});

// edit an existing rough filter's parameters, duplicating the filter first if
// it is shared with other items; when `target` is null the item's rough filter
// is located by structure
SPFilter* modify_filter_rough(SPItem* item, const RoughParams& params, SPFilter* target = nullptr);

// persisted defaults applied to newly added rough filters; storing makes the
// last used parameters the defaults for the next filter
RoughParams get_rough_defaults();
void store_rough_defaults(const RoughParams& params);

/// 'inkscape:uid' stamped on filters created by new_filter_rough /
/// add_rough_to_item; parallel to GRAIN_UID in the
/// "org.linea.filter.builtin.*" namespace (filter-chemistry.cpp,
/// builtin_filter_uid).
inline constexpr char ROUGH_UID[] = "org.linea.filter.builtin.rough";

/// Declarative field plan for generating the rough parameters UI
/// (util/auto-form.h). Declaration order is grid order.
const AutoForm::FieldPlan<RoughParams>& rough_plan();

} // namespace Linea::FilterRough

#endif
