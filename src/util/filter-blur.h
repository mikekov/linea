// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Gaussian blur filter support: parameter extraction and editing for the
 * standalone feGaussianBlur filter.
 *
 * Copyright (C) 2026 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef SEEN_UTIL_FILTER_BLUR_H
#define SEEN_UTIL_FILTER_BLUR_H

#include "util/auto-form.h"

class SPFilter;
class SPItem;

namespace Linea::FilterBlur {

/* Gaussian blur
 *
 * The standalone blur filter exposes a single parameter: the blur amount
 * as a percentage of the item's bounding-box perimeter — the same scale
 * modify_filter_gaussian_blur_amount writes.
 */
struct GaussianBlurParams {
    double blur = 0.0; // blur radius, percent of the bounding-box perimeter
};

// decode a gaussian blur filter's parameters
GaussianBlurParams blur_params(SPItem* item, SPFilter* filter);

/// Declarative field plan for generating the Gaussian blur parameters UI
/// (util/auto-form.h). Declaration order is grid order.
const AutoForm::FieldPlan<GaussianBlurParams>& gaussian_blur_plan();

} // namespace Linea::FilterBlur

#endif
