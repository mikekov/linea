// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Grain/noise filter support: parameter extraction and editing for the
 * feTurbulence-based grain filter.
 *
 * Copyright (C) 2026 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef SEEN_UTIL_FILTER_GRAIN_H
#define SEEN_UTIL_FILTER_GRAIN_H

#include <string>

#include "util/auto-form.h"

class SPDocument;
class SPFilter;
class SPItem;

namespace Linea::XML {
class Node;
}

namespace Linea::FilterGrain {

/* Grain filter
 *
 * feTurbulence noise desaturated to gray, blended over the source graphic in
 * 'overlay' mode, clipped to the source alpha and mixed back with the source
 * by an arithmetic composite — the structure produced by SVG noise filter
 * generators:
 *
 *   <feTurbulence type="fractalNoise" baseFrequency="0.7" numOctaves="3"
 *                 seed="0" stitchTiles="stitch" result="noise"/>
 *   <feColorMatrix in="noise" type="matrix" values="0.33 ... 1" result="gray"/>
 *   <feBlend in="SourceGraphic" in2="gray" mode="overlay" result="blend"/>
 *   <feComposite in="blend" in2="SourceGraphic" operator="in" result="inside"/>
 *   <feComposite in="inside" in2="SourceGraphic" operator="arithmetic"
 *                k1="0" k2="0.45" k3="0.55" k4="0"/>
 *
 * The last composite mixes k2 * clipped noise + k3 * source, so k2 is the grain strength.
 */
struct GrainParams {
    double frequency = 0.70;           // feTurbulence baseFrequency
    int octaves = 3;                   // feTurbulence numOctaves
    double strength = 0.75;            // grain mix, 0.0-1.0 (arithmetic k2; k3 = 100% − k2)
    int seed = 27;                     // feTurbulence seed
    std::string type = "fractalNoise"; // feTurbulence type: fractalNoise | turbulence
};

// does the filter repr consist of exactly the grain primitive sequence?
bool filter_repr_is_grain(Linea::XML::Node* repr);

// decode a grain filter's parameters
GrainParams grain_params(SPFilter* filter);

// create a new grain filter with the given parameters (not yet attached to
// any item)
SPFilter* new_filter_grain(SPDocument* document, const GrainParams& params);

// create a grain filter with the given parameters and attach it to the item
SPFilter* add_grain_to_item(SPItem* item, const GrainParams& params = {});

// edit an existing grain filter's parameters, duplicating the filter first if
// it is shared with other items; when `target` is null the item's grain filter
// is located by structure
SPFilter* modify_filter_grain(SPItem* item, const GrainParams& params, SPFilter* target = nullptr);

// persisted defaults applied to newly added grain filters; storing makes the
// last used parameters the defaults for the next filter
GrainParams get_grain_defaults();
void store_grain_defaults(const GrainParams& params);

/// 'inkscape:uid' stamped on filters created by new_filter_grain /
/// add_grain_to_item; parallel to DROP_SHADOW_UID, but the grain filter has no
/// extension, so it uses the "org.linea.filter.builtin.*" namespace
/// (filter-chemistry.cpp, builtin_filter_uid).
inline constexpr char GRAIN_UID[] = "org.linea.filter.builtin.grain";

/// Declarative field plan for generating the grain parameters UI
/// (util/auto-form.h). Declaration order is grid order.
const AutoForm::FieldPlan<GrainParams>& grain_plan();

} // namespace Linea::FilterGrain

#endif
