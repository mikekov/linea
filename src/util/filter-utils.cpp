// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Filter discovery and editing helpers for per-item filters.
 *
 * Copyright (C) 2026 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "filter-utils.h"

#include <cstring>
#include <sstream>
#include <glibmm.h>
#include <glibmm/i18n.h>

#include "desktop.h"
#include "document-undo.h"
#include "document.h"
#include "extension/db.h"
#include "extension/effect.h"
#include "filter-chemistry.h"
#include "object/sp-filter.h"
#include "object/sp-item.h"
#include "selection.h"
#include "style.h"
#include "ui/icon-names.h"
#include "util/cast.h"

namespace Linea {

std::string filter_display_name(const SPFilter* filter) {
    if (!filter) return {};
    const auto label = filter->label();
    const auto id = filter->getId();
    const std::string name = label ? label.data() : id ? id.data() : _("filter");
    return !id.has_content() || name == id ? name : name + " (" + id.data() + ")";
}

void rename_filter(SPFilter* filter, const char* label) {
    if (!filter || !filter->document || !filter->getRepr()) return;
    const auto value = label && *label ? label : nullptr;
    if (filter->label() == value) return;
    filter->setLabel(value);
    DocumentUndo::done(filter->document, RC_("Undo", "Rename filter"), INKSCAPE_ICON("dialog-filters"));
}

/// Create a new filter with the given primitive type and attach it to the item.
/// For Gaussian blur, use the blur-specific helper that computes radius from
/// a percentage of the bounding box; for all others, create a fresh filter
/// with a single primitive.
void add_filter_to_item(SPItem* item, Linea::Filters::FilterPrimitiveType type) {
    if (!item || !item->document) return;

    if (type == Linea::Filters::NR_FILTER_GAUSSIANBLUR) {
        // Default to 10% blur, matching the GTK "add blur" button.
        modify_filter_gaussian_blur_amount(item, 10.0);
        return;
    }

    auto filter = new_filter(item->document);
    filter->getRepr()->setAttribute("inkscape:uid", builtin_filter_uid(type).c_str());
    auto count = item->document->getResourceList("filter").size();
    std::ostringstream os;
    os << _("filter") << count;
    filter->setLabel(os.str().c_str());
    filter_add_primitive(filter, type);
    attach_filter_to_item(item, filter);
}

void attach_filter_to_item(SPItem* item, SPFilter* filter) {
    if (!item || !filter) return;

    append_filter_url(item, filter);
    item->updateRepr(SP_OBJECT_MODIFIED_FLAG | SP_OBJECT_STYLE_MODIFIED_FLAG);
}

SPFilter* find_item_filter(SPItem* item, const char* uid, bool (*matches)(Linea::XML::Node*)) {
    if (!item || !item->style || !item->style->filter.set) return nullptr;

    SPFilter* structural = nullptr;
    for (auto filter : item->style->filters()) {
        if (!filter) continue;
        if (uid && filter->filter_uid == uid) {
            return filter;
        }
        if (!structural && matches && matches(filter->getRepr())) {
            structural = filter;
        }
    }
    return structural;
}

bool apply_filter_effect_to_selection(SPDesktop* desktop, const char* effect_id) {
    if (!desktop || !effect_id || !*effect_id) return false;

    auto ext = Linea::Extension::db.get(effect_id);
    auto effect = dynamic_cast<Linea::Extension::Effect*>(ext);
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

/// The two feTurbulence 'type' values, labeled as in the SVG noise filter
/// generator.
std::span<const AutoForm::EnumOption> turbulence_noise_type_options() {
    static const AutoForm::EnumOption options[] = {
        {"fractalNoise", _("Soft")},
        {"turbulence", _("Sharp")},
    };
    return options;
}

/**
 * Does the filter repr consist of exactly the given primitive tag sequence?
 * Used to recognize well-known filters structurally rather than by their
 * user-editable inkscape:label.
 */
bool filter_repr_matches(Linea::XML::Node* repr, std::span<const char* const> structure) {
    if (!repr) return false;

    size_t i = 0;
    for (auto p = repr->firstChild(); p; p = p->next()) {
        const auto name = p->name();
        if (name.missing()) continue;
        if (i >= structure.size() || name != structure[i]) {
            return false;
        }
        ++i;
    }
    return i == structure.size();
}

} // namespace Linea
