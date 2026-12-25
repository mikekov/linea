// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Various utility methods for filters
 *
 * Authors:
 *   Hugo Rodrigues
 *   bulia byak
 *   Niko Kiirala
 *
 * Copyright (C) 2006,2007 authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef SEEN_SP_FILTER_CHEMISTRY_H
#define SEEN_SP_FILTER_CHEMISTRY_H

#include <map>
#include <string>

#include "display/nr-filter-types.h"
#include "style-enums.h"

class SPDocument;
class SPFilter;
class SPFilterPrimitive;
class SPItem;
class SPObject;

SPFilterPrimitive* filter_add_primitive(SPFilter* filter, Linea::Filters::FilterPrimitiveType);
// 'inkscape:uid' stamped on filters created by a built-in (non-extension)
// effect of the given primitive type, e.g. the ad-hoc Gaussian blur
std::string builtin_filter_uid(Linea::Filters::FilterPrimitiveType type);
SPFilter* new_filter(SPDocument* document);
SPFilter* new_filter_gaussian_blur(SPDocument* document, double stdDeviation, double expansion);
SPFilter* new_filter_simple_from_item(SPDocument* document, SPItem* item, const char* mode, double stdDeviation);
SPFilter* modify_filter_gaussian_blur_from_item(SPDocument* document, SPItem* item, double stdDeviation);
// set the stdDeviation of the (first) gaussian blur inside the given filter,
// duplicating the filter first if other items share it
SPFilter* modify_filter_gaussian_blur_on_filter(SPDocument* document, SPItem* item, SPFilter* filter,
                                                double stdDeviation);
void remove_filter(SPObject* item, bool recursive);
// how many times each filter is referenced by object styles in the document
std::map<SPFilter*, int> filter_usage_counts(SPDocument* document);
// remove a single filter reference from the item's filter list; if it is the
// only reference, the whole 'filter' property is unset
void remove_filter_url(SPItem* item, SPFilter* filter);
// append a filter reference to the end of the item's filter list
void append_filter_url(SPItem* item, SPFilter* filter);
// replace every reference to old_filter in the item's filter list with new_filter
void replace_filter_url(SPItem* item, SPFilter* old_filter, SPFilter* new_filter);
// if the item's filter is referenced by other objects as well, duplicate it so
// that editing it does not affect those other objects; returns the filter the
// item ends up using (the original or the duplicate), or nullptr if none
SPFilter* ensure_unshared_filter(SPItem* item, SPFilter* filter);
void remove_hidder_filter(SPObject* item);
bool has_hidder_filter(const SPObject* item);
bool remove_filter_gaussian_blur(SPObject* item);
void remove_filter_legacy_blend(SPObject* item);
SPBlendMode filter_get_legacy_blend(SPObject* item);
bool filter_is_single_gaussian_blur(SPFilter* filter);
double get_single_gaussian_blur_radius(SPFilter* filter);
bool set_blend_mode(SPItem* item, SPBlendMode mode);
bool clear_blend_mode(SPItem* item);
// add/change Gausian blur filter with percent 'amount'
bool modify_filter_gaussian_blur_amount(SPItem* item, double amount);
// same, but edits the blur inside the given filter element specifically
bool modify_filter_gaussian_blur_amount_on_filter(SPItem* item, SPFilter* filter, double amount);

#endif
