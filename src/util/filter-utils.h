// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Filter discovery and editing helpers for per-item filters.
 *
 * Copyright (C) 2026 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef SEEN_SP_FILTER_UTILS_H
#define SEEN_SP_FILTER_UTILS_H

#include <span>

#include "display/nr-filter-types.h"

class SPDesktop;
class SPItem;
class SPObject;

namespace Linea::XML {
class Node;
}

namespace Linea {

// create a new filter with the given primitive type and attach it to the item;
// for Gaussian blur, computes the radius as a percentage of the item's bounds
void add_filter_to_item(SPItem* item, Linea::Filters::FilterPrimitiveType type);

// apply the extension filter effect with the given id to every item in the
// desktop's selection; parameterized effects open their prefs dialog instead
// (which applies and records its own undo); returns true if the effect ran
bool apply_filter_effect_to_selection(SPDesktop* desktop, const char* effect_id);

// does the filter repr consist of exactly the given primitive tag sequence?
bool filter_repr_matches(Linea::XML::Node* repr, std::span<const char* const> structure);

} // namespace Linea

#endif
