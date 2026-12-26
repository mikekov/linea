// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Filter display info: classify the filter attached to an object for
 * presentation purposes (dedicated controls vs generic fallback).
 *
 * Copyright (C) 2026 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef SEEN_UTIL_FILTER_DISPLAY_INFO_H
#define SEEN_UTIL_FILTER_DISPLAY_INFO_H

#include <string>

#include "util/filter-blur.h"
#include "util/filter-grain.h"
#include "util/filter-rough.h"
#include "util/filter-shadow.h"

class SPFilter;
class SPItem;

namespace Linea {

/// Classification of a single filter element in an item's filter list, for
/// display purposes (dedicated controls vs generic fallback).
struct FilterDisplayInfo {
    SPFilter* filter = nullptr;
    bool is_gaussian_blur = false;
    bool is_drop_shadow = false;
    bool is_grain = false;
    bool is_rough = false;
    FilterBlur::GaussianBlurParams gaussian_blur;
    FilterShadow::DropShadowParams drop_shadow;
    FilterGrain::GrainParams grain;
    FilterRough::RoughParams rough;
    std::string label;
};

// classify one filter element for display; the filter's 'inkscape:uid' is
// matched first and primitive structure is only inspected for untagged
// filters
FilterDisplayInfo get_filter_display_info(SPItem* item, SPFilter* filter);

} // namespace Linea

#endif
