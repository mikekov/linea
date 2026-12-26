// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Filter display info: classify the filter attached to an object for
 * presentation purposes (dedicated controls vs generic fallback).
 *
 * Copyright (C) 2026 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "filter-display-info.h"

#include <glibmm/i18n.h>

#include "extension/db.h"
#include "extension/extension.h"
#include "filter-chemistry.h"
#include "filter-enums.h"
#include "object/filters/sp-filter-primitive.h"
#include "object/sp-filter.h"
#include "util/cast.h"

namespace Linea {

FilterDisplayInfo get_filter_display_info(SPItem* item, SPFilter* filter) {
    FilterDisplayInfo info;
    info.filter = filter;

    const auto& uid = filter->filter_uid;
    if (!uid.empty()) {
        if (uid == builtin_filter_uid(Linea::Filters::NR_FILTER_GAUSSIANBLUR)) {
            info.is_gaussian_blur = true;
            info.gaussian_blur = FilterBlur::blur_params(item, filter);
            info.label =
                _(FPConverter.get_label(Linea::Filters::NR_FILTER_GAUSSIANBLUR).c_str());
        } else if (uid == FilterShadow::DROP_SHADOW_UID) {
            info.is_drop_shadow = true;
            info.drop_shadow = FilterShadow::drop_shadow_params(item, filter);
            info.label = _("Shadow");
        } else if (uid == FilterGrain::GRAIN_UID) {
            info.is_grain = true;
            info.grain = FilterGrain::grain_params(filter);
            info.label = _("Grain");
        } else if (uid == FilterRough::ROUGH_UID) {
            info.is_rough = true;
            info.rough = FilterRough::rough_params(filter);
            info.label = _("Rough");
        } else {
            // Another tagged effect: name it via the extension registry,
            // falling back to its own label and then the raw uid.
            if (auto ext = Linea::Extension::db.get(uid.c_str())) {
                if (auto name = ext->get_name()) {
                    info.label = name;
                }
            }
            if (info.label.empty()) {
                if (auto label = filter->getRepr()->attribute("inkscape:label").data()) {
                    info.label = label;
                } else {
                    info.label = uid;
                }
            }
        }
        return info;
    }

    // Untagged filters are recognized structurally.
    auto repr = filter->getRepr();
    if (FilterShadow::filter_repr_is_drop_shadow(repr)) {
        info.is_drop_shadow = true;
        info.drop_shadow = FilterShadow::drop_shadow_params(item, filter);
        info.label = _("Shadow");
        return info;
    }
    if (FilterGrain::filter_repr_is_grain(repr)) {
        info.is_grain = true;
        info.grain = FilterGrain::grain_params(filter);
        info.label = _("Grain");
        return info;
    }
    if (FilterRough::filter_repr_is_rough(repr)) {
        info.is_rough = true;
        info.rough = FilterRough::rough_params(filter);
        info.label = _("Rough");
        return info;
    }

    size_t primitives = 0;
    SPFilterPrimitive* only = nullptr;
    for (auto& child : filter->children) {
        if (auto p = cast<SPFilterPrimitive>(&child)) {
            ++primitives;
            only = p;
        }
    }
    if (primitives == 1 && only && only->getRepr()) {
        auto id = FPConverter.get_id_from_key(only->getRepr()->name().c_str());
        info.label = _(FPConverter.get_label(id).c_str());
        if (id == Linea::Filters::NR_FILTER_GAUSSIANBLUR) {
            info.is_gaussian_blur = true;
            info.gaussian_blur = FilterBlur::blur_params(item, filter);
        }
    } else if (primitives > 1) {
        info.label = _("Compound filter");
    } else if (auto label = repr->attribute("inkscape:label").data()) {
        info.label = label;
    } else {
        info.label = _("Filter");
    }

    return info;
}

} // namespace Linea
