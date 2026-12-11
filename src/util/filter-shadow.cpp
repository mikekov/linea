// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Filter display info: classify the filter attached to an object for
 * presentation purposes (dedicated controls vs generic fallback).
 *
 * Copyright (C) 2026 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "filter-shadow.h"

#include <cstring>
#include <vector>
#include <glibmm.h>

#include "document.h"
#include "filter-chemistry.h"
#include "filter-enums.h"
#include "filter-utils.h"
#include "object/sp-defs.h"
#include "object/sp-filter.h"
#include "object/sp-item.h"
#include "preferences.h"
#include "style.h"
#include "util/cast.h"

namespace Linea::FilterShadow {

/**
 * Preference key root shared with the Drop Shadow filter effect's parameter
 * storage (InxParameter::pref_name()).
 */
#define DROP_SHADOW_PREF "/extensions/org.inkscape.effect.filter.ColorDropShadow."

/**
 * The primitive sequence ColorizableDropShadow::get_filter_text generates —
 * used to recognise the filter structurally rather than by its user-editable
 * inkscape:label.
 */
static constexpr const char* DROP_SHADOW_STRUCTURE[] = {"svg:feFlood", "svg:feGaussianBlur", "svg:feOffset",
                                                        "svg:feComposite", "svg:feComposite"};

/**
 * Count how many times the filter is used by the styles of o and its
 * descendants
 */
static guint count_filter_hrefs(SPObject* o, SPFilter* filter) {
    if (!o) {
        return 1;
    }

    guint i = 0;

    SPStyle* style = o->style;
    if (style && style->filter.set && style->getFilter() == filter) {
        i++;
    }

    for (auto& child : o->children) {
        i += count_filter_hrefs(&child, filter);
    }

    return i;
}

/**
 * If the item's filter is referenced by other objects as well, duplicate it
 * so that editing it does not affect those other objects. Returns the filter
 * the item actually ends up using (the original or the duplicate), or
 * nullptr if the item has no filter.
 */
static SPFilter* ensure_unshared_filter(SPItem* item) {
    if (!item || !item->style || !item->style->filter.set) {
        return nullptr;
    }

    SPFilter* filter = item->style->getFilter();
    if (!filter) {
        // We reach here when filter.set is true, but the href is not found
        // in the document
        return nullptr;
    }

    // If there are more users for this filter, duplicate it
    if (filter->hrefcount > count_filter_hrefs(item, filter)) {
        Inkscape::XML::Document* xml_doc = item->document->getReprDoc();
        Inkscape::XML::Node* repr = filter->getRepr()->duplicate(xml_doc);
        SPDefs* defs = item->document->getDefs();
        defs->appendChild(repr);

        filter = cast<SPFilter>(item->document->getObjectByRepr(repr));
        Inkscape::GC::release(repr);
        sp_style_set_property_url(item, "filter", filter, false);
    }

    return filter;
}

bool filter_is_drop_shadow(SPObject* object) {
    auto item = cast<SPItem>(object);
    if (!item || !item->style || !item->style->filter.set || !item->style->getFilter()) return false;

    auto repr = item->style->getFilter()->getRepr();
    if (!repr) return false;

    size_t i = 0;
    for (auto p = repr->firstChild(); p; p = p->next()) {
        const char* name = p->name();
        if (!name) continue;
        if (i >= std::size(DROP_SHADOW_STRUCTURE) || strcmp(name, DROP_SHADOW_STRUCTURE[i]) != 0) return false;
        ++i;
    }
    return i == std::size(DROP_SHADOW_STRUCTURE);
}

std::optional<DropShadowParams> object_query_drop_shadow_filter(SPObject* object) {
    if (!filter_is_drop_shadow(object)) return {};

    auto item = cast<SPItem>(object);
    double expansion = item->i2dt_affine().descrim();
    if (expansion == 0) {
        expansion = 1.0;
    }

    DropShadowParams params;
    std::vector<Inkscape::XML::Node*> composites;

    auto repr = item->style->getFilter()->getRepr();
    for (auto p = repr->firstChild(); p; p = p->next()) {
        const char* name = p->name();
        if (strcmp(name, "svg:feGaussianBlur") == 0) {
            if (auto v = p->attribute("stdDeviation")) {
                params.blur = g_ascii_strtod(v, nullptr) * expansion;
            }
        } else if (strcmp(name, "svg:feOffset") == 0) {
            if (auto v = p->attribute("dx")) {
                params.xoffset = g_ascii_strtod(v, nullptr) * expansion;
            }
            if (auto v = p->attribute("dy")) {
                params.yoffset = g_ascii_strtod(v, nullptr) * expansion;
            }
        } else if (strcmp(name, "svg:feFlood") == 0) {
            if (auto v = p->attribute("flood-color")) {
                if (auto color = Inkscape::Colors::Color::parse(v)) {
                    params.color = *color;
                }
            }
            if (auto v = p->attribute("flood-opacity")) {
                params.color.setOpacity(g_ascii_strtod(v, nullptr));
            }
        } else if (strcmp(name, "svg:feComposite") == 0) {
            composites.push_back(p);
        }
    }

    // Decode the shadow type and the "use object's color" flag from the
    // composite wiring, mirroring the option mapping in
    // ColorizableDropShadow::get_filter_text().
    if (composites.size() == 2) {
        const char* comp2op = composites[1]->attribute("operator");
        const char* comp2in2 = composites[1]->attribute("in2");
        if (comp2op && comp2in2) {
            if (strcmp(comp2op, "over") == 0) {
                params.type = "outer";
            } else if (strcmp(comp2op, "out") == 0) {
                params.type = "outercut";
            } else if (strcmp(comp2op, "in") == 0) {
                params.type = "innercut";
            } else if (strcmp(comp2op, "atop") == 0) {
                params.type = strcmp(comp2in2, "comp1") == 0 ? "shadow" : "inner";
            }
        }
        const char* comp1in1 = composites[0]->attribute("in");
        const char* comp1in2 = composites[0]->attribute("in2");
        if (comp1in1 && comp1in2 && strcmp(comp1in1, "offset") == 0 && strcmp(comp1in2, "flood") == 0) {
            params.objcolor = true;
        }
    }

    return params;
}

SPFilter* modify_filter_drop_shadow(SPItem* item, const DropShadowParams& params) {
    SPFilter* filter = ensure_unshared_filter(item);
    if (!filter) return nullptr;

    double expansion = item->i2dt_affine().descrim();
    if (expansion == 0) {
        expansion = 1.0;
    }

    // Resolve the composite wiring for the requested shadow type, mirroring
    // the option mapping in ColorizableDropShadow::get_filter_text().
    const char* comp1op;
    const char* comp1in1 = "flood";
    const char* comp1in2 = "offset";
    const char* comp2op;
    const char* comp2in1;
    const char* comp2in2;
    bool objcolor = params.objcolor;

    if (params.type == "inner") {
        comp1op = "out";
        comp2op = "atop";
        comp2in1 = "comp1";
        comp2in2 = "SourceGraphic";
    } else if (params.type == "outercut") {
        comp1op = "in";
        comp2op = "out";
        comp2in1 = "comp1";
        comp2in2 = "SourceGraphic";
    } else if (params.type == "innercut") {
        comp1op = "out";
        comp2op = "in";
        comp2in1 = "comp1";
        comp2in2 = "SourceGraphic";
        if (objcolor) {
            std::swap(comp2in1, comp2in2);
            objcolor = false; // don't swap comp1 inputs later
        }
    } else if (params.type == "shadow") {
        comp1op = "in";
        comp2op = "atop";
        comp2in1 = "comp1";
        comp2in2 = "comp1";
    } else { // outer
        comp1op = "in";
        comp2op = "over";
        comp2in1 = "SourceGraphic";
        comp2in2 = "comp1";
    }
    if (objcolor) {
        std::swap(comp1in1, comp1in2);
    }

    int composite_index = 0;
    auto repr = filter->getRepr();
    for (auto p = repr->firstChild(); p; p = p->next()) {
        const char* name = p->name();
        if (strcmp(name, "svg:feGaussianBlur") == 0) {
            p->setAttributeSvgDouble("stdDeviation", params.blur / expansion);
        } else if (strcmp(name, "svg:feOffset") == 0) {
            p->setAttributeSvgDouble("dx", params.xoffset / expansion);
            p->setAttributeSvgDouble("dy", params.yoffset / expansion);
        } else if (strcmp(name, "svg:feFlood") == 0) {
            p->setAttribute("flood-color", params.color.toString(false).c_str());
            p->setAttributeSvgDouble("flood-opacity", params.color.getOpacity());
        } else if (strcmp(name, "svg:feComposite") == 0) {
            if (composite_index == 0) {
                p->setAttribute("operator", comp1op);
                p->setAttribute("in", comp1in1);
                p->setAttribute("in2", comp1in2);
            } else if (composite_index == 1) {
                p->setAttribute("operator", comp2op);
                p->setAttribute("in", comp2in1);
                p->setAttribute("in2", comp2in2);
            }
            ++composite_index;
        }
    }

    filter->update_filter_region(item);
    sp_style_set_property_url(item, "filter", filter, false);
    return filter;
}

DropShadowParams get_drop_shadow_defaults() {
    auto prefs = Inkscape::Preferences::get();
    DropShadowParams params;
    params.blur = prefs->getDouble(DROP_SHADOW_PREF "blur", 3.0);
    params.xoffset = prefs->getDouble(DROP_SHADOW_PREF "xoffset", 6.0);
    params.yoffset = prefs->getDouble(DROP_SHADOW_PREF "yoffset", 6.0);
    params.color = prefs->getColor(DROP_SHADOW_PREF "color", "#0000007f");
    params.type = prefs->getString(DROP_SHADOW_PREF "type", "outer").raw();
    params.objcolor = prefs->getBool(DROP_SHADOW_PREF "objcolor", false);
    return params;
}

void store_drop_shadow_defaults(const DropShadowParams& params) {
    auto prefs = Inkscape::Preferences::get();
    prefs->setDouble(DROP_SHADOW_PREF "blur", params.blur);
    prefs->setDouble(DROP_SHADOW_PREF "xoffset", params.xoffset);
    prefs->setDouble(DROP_SHADOW_PREF "yoffset", params.yoffset);
    prefs->setColor(DROP_SHADOW_PREF "color", params.color);
    prefs->setString(DROP_SHADOW_PREF "type", params.type);
    prefs->setBool(DROP_SHADOW_PREF "objcolor", params.objcolor);
}

#undef DROP_SHADOW_PREF

FilterDisplayInfo get_filter_display_info(SPObject* object) {
    FilterDisplayInfo info;

    auto item = cast<SPItem>(object);
    if (!item) return info;

    info.count = get_filter_primitive_count(object);
    if (info.count == 0) return info;

    if (auto shadow = object_query_drop_shadow_filter(object)) {
        info.is_drop_shadow = true;
        info.drop_shadow = *shadow;
        info.label = _("Drop Shadow");
        return info;
    }

    if (info.count == 1) {
        auto primitive = get_first_filter_component(object);
        if (primitive && primitive->getRepr()) {
            auto id = FPConverter.get_id_from_key(primitive->getRepr()->name());
            info.label = _(FPConverter.get_label(id).c_str());
            if (id == Inkscape::Filters::NR_FILTER_GAUSSIANBLUR) {
                info.is_gaussian_blur = true;
                if (auto percent = object_query_blur_percent(object)) {
                    info.blur_percent = *percent;
                }
            }
        }
    } else {
        // Without a reliable way to distinguish a single extension filter from
        // a merged/compound one, always use the generic label.
        info.label = _("Compound filter");
    }

    return info;
}

} // namespace Linea::FilterShadow
