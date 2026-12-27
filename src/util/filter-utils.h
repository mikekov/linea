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
#include <string>

#include "display/nr-filter-types.h"
#include "util/auto-form.h"

class SPDesktop;
class SPFilter;
class SPItem;
class SPObject;

namespace Linea::XML {
class Node;
}

namespace Linea {

std::string filter_display_name(const SPFilter* filter);
void rename_filter(SPFilter* filter, const char* label);

// create a new filter with the given primitive type and attach it to the item;
// for Gaussian blur, computes the radius as a percentage of the item's bounds
void add_filter_to_item(SPItem* item, Linea::Filters::FilterPrimitiveType type);

// apply the extension filter effect with the given id to every item in the
// desktop's selection; parameterized effects open their prefs dialog instead
// (which applies and records its own undo); returns true if the effect ran
bool apply_filter_effect_to_selection(SPDesktop* desktop, const char* effect_id);

// attach an existing filter to the item's filter list and update the item repr
void attach_filter_to_item(SPItem* item, SPFilter* filter);

// find a filter attached to the item: a filter carrying `uid` wins; untagged
// filters are matched structurally by `matches`
SPFilter* find_item_filter(SPItem* item, const char* uid, bool (*matches)(Linea::XML::Node*));

// does the filter repr consist of exactly the given primitive tag sequence?
bool filter_repr_matches(Linea::XML::Node* repr, std::span<const char* const> structure);

// labeled feTurbulence noise-type choices shared by noise-based filters
std::span<const AutoForm::EnumOption> turbulence_noise_type_options();

} // namespace Linea

#endif
