// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Filter discovery and editing helpers for per-item filters.
 *
 * Copyright (C) 2026 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "filter-utils.h"

#include <sstream>
#include <glibmm.h>
#include <glibmm/i18n.h>

#include "desktop.h"
#include "document.h"
#include "document-undo.h"
#include "extension/db.h"
#include "extension/effect.h"
#include "filter-chemistry.h"
#include "object/sp-item.h"
#include "selection.h"
#include "style.h"
#include "ui/icon-names.h"
#include "util/cast.h"

namespace Linea {

// Matches the BLUR_MULTIPLIER used in filter-chemistry.cpp and the GTK panel.
constexpr double BLUR_MULTIPLIER = 4.0;

/// Create a new filter with the given primitive type and attach it to the item.
/// For Gaussian blur, use the blur-specific helper that computes radius from
/// a percentage of the bounding box; for all others, create a fresh filter
/// with a single primitive.
void add_filter_to_item(SPItem* item, Inkscape::Filters::FilterPrimitiveType type) {
    if (!item || !item->document) return;

    if (type == Inkscape::Filters::NR_FILTER_GAUSSIANBLUR) {
        // Default to 10% blur, matching the GTK "add blur" button.
        modify_filter_gaussian_blur_amount(item, 10.0);
        return;
    }

    auto filter = new_filter(item->document);
    auto count = item->document->getResourceList("filter").size();
    std::ostringstream os;
    os << _("filter") << count;
    filter->setLabel(os.str().c_str());
    filter_add_primitive(filter, type);
    sp_style_set_property_url(item, "filter", filter, false);
    item->updateRepr(SP_OBJECT_MODIFIED_FLAG | SP_OBJECT_STYLE_MODIFIED_FLAG);
}

bool apply_filter_effect_to_selection(SPDesktop* desktop, const char* effect_id) {
    if (!desktop || !effect_id || !*effect_id) return false;

    auto ext = Inkscape::Extension::db.get(effect_id);
    auto effect = dynamic_cast<Inkscape::Extension::Effect*>(ext);
    if (!effect) return false;

    if (effect->takes_input()) {
        // The prefs dialog applies the filter and handles its own undo.
        return effect->prefs(desktop);
    }

    bool applied = false;
    for (auto object : desktop->getSelection()->items()) {
        if (auto item = cast<SPItem>(object)) {
            applied |= effect->apply_filter(item);
        }
    }
    if (!applied) return false;

    DocumentUndo::done(desktop->getDocument(), RC_("Undo", "Add filter"), INKSCAPE_ICON("dialog-filters"));
    return true;
}

std::optional<double> object_query_blur_percent(SPObject* object) {
    auto item = cast<SPItem>(object);
    if (!item) return {};

    auto radius = object_query_blur_filter(item);
    if (!radius) return {};

    auto bbox = item->desktopGeometricBounds();
    if (!bbox) return {};

    double perimeter = bbox->dimensions()[Geom::X] + bbox->dimensions()[Geom::Y];
    if (perimeter <= 0) return {};

    return std::sqrt(*radius * BLUR_MULTIPLIER / perimeter) * 100.0;
}

} // namespace Linea
