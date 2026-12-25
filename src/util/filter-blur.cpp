// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Gaussian blur filter support: parameter extraction and editing for the
 * standalone feGaussianBlur filter.
 *
 * Copyright (C) 2026 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "filter-blur.h"

#include <cmath>
#include <optional>
#include <glibmm/i18n.h>

#include "object/filters/gaussian-blur.h"
#include "object/sp-filter.h"
#include "object/sp-item.h"
#include "util/cast.h"

namespace Linea::FilterBlur {

// Matches the BLUR_MULTIPLIER used by modify_filter_gaussian_blur_amount in
// filter-chemistry.cpp.
constexpr double BLUR_MULTIPLIER = 4.0;

// Radius of the first gaussian blur primitive inside `filter`, in desktop
// units (scaled by the item's transform expansion).
static std::optional<double> blur_radius(SPItem* item, SPFilter* filter) {
    for (auto& child : filter->children) {
        if (auto blur = cast<SPGaussianBlur>(&child)) {
            double radius =
                blur->get_std_deviation().getNumber() * item->i2dt_affine().descrim();
            if (!std::isnan(radius)) {
                return radius;
            }
        }
    }
    return {};
}

// Blur strength as a percentage of the item's bounding-box perimeter, the
// same scale modify_filter_gaussian_blur_amount writes.
static double blur_percent(SPItem* item, SPFilter* filter) {
    auto radius = blur_radius(item, filter);
    auto bbox = item->desktopGeometricBounds();
    if (!radius || !bbox) return 0.0;

    double perimeter = bbox->dimensions()[Geom::X] + bbox->dimensions()[Geom::Y];
    if (perimeter <= 0) return 0.0;

    return std::sqrt(*radius * BLUR_MULTIPLIER / perimeter) * 100.0;
}

GaussianBlurParams blur_params(SPItem* item, SPFilter* filter) {
    return {.blur = blur_percent(item, filter)};
}

const AutoForm::FieldPlan<GaussianBlurParams>& gaussian_blur_plan() {
    using W = AutoForm::WidgetHint;
    // The single control from blur-params-widget.ui — the
    // percent-of-perimeter blur amount shared with
    // modify_filter_gaussian_blur_amount.
    static const AutoForm::FieldPlan<GaussianBlurParams> plan = {
        {{.id = "blur",
          .label = _("Blur Radius"),
          .tooltip = _("Blur filter"),
          .widget = W::SpinScale,
          .layout = AutoForm::LayoutHint::Wide,
          .max = 100.0,
          .step = 1.0,
          .digits = 0,
          .suffix = "%"},
         &GaussianBlurParams::blur},
    };
    return plan;
}

} // namespace Linea::FilterBlur
