// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Various utility methods for filters
 *
 * Authors:
 *   Hugo Rodrigues
 *   bulia byak
 *   Niko Kiirala
 *   Jon A. Cruz <jon@joncruz.org>
 *   Abhishek Sharma
 *
 * Copyright (C) 2006-2008 authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "filter-chemistry.h"

#include <cstring>
#include <functional>
#include <map>
#include <glibmm.h>

#include "desktop-style.h"
#include "document.h"
#include "filter-enums.h"
#include "object/filters/blend.h"
#include "object/filters/gaussian-blur.h"
#include "object/sp-defs.h"
#include "object/sp-item.h"
#include "object/sp-root.h"
#include "style.h"

/**
 * Count how many times the filter is used by the styles of obj and its
 * descendants
 */
static guint count_filter_hrefs(SPObject* obj, SPFilter* filter) {
    if (!obj) return 1;

    guint i = 0;

    SPStyle* style = obj->style;
    if (style && style->filter.set) {
        for (auto f : style->filters()) {
            if (f == filter) {
                i++;
            }
        }
    }

    for (auto& child : obj->children) {
        i += count_filter_hrefs(&child, filter);
    }

    return i;
}

/**
 * Count how many times each filter is referenced by the styles of obj and its
 * descendants
 */
static void count_filter_hrefs(SPObject* obj, std::map<SPFilter*, int>& counts) {
    if (!obj) return;

    SPStyle* style = obj->style;
    if (style && style->filter.set) {
        for (auto f : style->filters()) {
            if (f) {
                ++counts[f];
            }
        }
    }

    for (auto& child : obj->children) {
        count_filter_hrefs(&child, counts);
    }
}

std::map<SPFilter*, int> filter_usage_counts(SPDocument* document) {
    std::map<SPFilter*, int> counts;
    if (document) {
        count_filter_hrefs(document->getRoot(), counts);
    }
    return counts;
}

/**
 * If the item's filter is referenced by other objects as well, duplicate it
 * so that editing it does not affect those other objects. Returns the filter
 * the item actually ends up using (the original or the duplicate), or
 * nullptr if the item has no filter.
 */
SPFilter* ensure_unshared_filter(SPItem* item, SPFilter* filter) {
    if (!filter) {
        return nullptr;
    }

    // If there are more users for this filter, duplicate it
    if (filter->hrefcount > count_filter_hrefs(item, filter)) {
        Linea::XML::Document* xml_doc = item->document->getReprDoc();
        Linea::XML::Node* repr = filter->getRepr()->duplicate(xml_doc);
        SPDefs* defs = item->document->getDefs();
        defs->appendChild(repr);

        SPFilter* old_filter = filter;
        filter = cast<SPFilter>(item->document->getObjectByRepr(repr));
        Linea::GC::release(repr);

        // Re-point only this item's reference at the duplicate, keeping the
        // rest of its filter list and other users of the filter intact.
        replace_filter_url(item, old_filter, filter);
    }

    return filter;
}

std::string builtin_filter_uid(Linea::Filters::FilterPrimitiveType type) {
    // e.g. "org.linea.filter.builtin.feGaussianBlur"; parallel to the
    // "org.inkscape.effect.filter.*" ids extension effects are tagged with
    auto key = FPConverter.get_key(type);
    return "org.linea.filter.builtin." + key.substr(key.find(':') + 1);
}

SPFilter* new_filter(SPDocument* document) {
    g_return_val_if_fail(document != nullptr, NULL);

    SPDefs* defs = document->getDefs();

    Linea::XML::Document* xml_doc = document->getReprDoc();

    // create a new filter
    Linea::XML::Node* repr;
    repr = xml_doc->createElement("svg:filter");

    // Inkscape now supports both sRGB and linear color-interpolation-filters.
    // But, for the moment, keep sRGB as default value for new filters
    // (historically set to sRGB and doesn't require conversion between
    // filter cairo surfaces and other types of cairo surfaces).
    SPCSSAttr* css = sp_repr_css_attr_new();
    sp_repr_css_set_property(css, "color-interpolation-filters", "sRGB");
    sp_repr_css_change(repr, css, "style");
    sp_repr_css_attr_unref(css);

    // Append the new filter node to defs
    defs->appendChild(repr);
    Linea::GC::release(repr);

    // get corresponding object
    auto f = cast<SPFilter>(document->getObjectByRepr(repr));

    g_assert(f != nullptr);

    return f;
}

SPFilterPrimitive* filter_add_primitive(SPFilter* filter, const Linea::Filters::FilterPrimitiveType type) {
    Linea::XML::Document* xml_doc = filter->document->getReprDoc();

    // create filter primitive node
    Linea::XML::Node* repr;
    repr = xml_doc->createElement(FPConverter.get_key(type).c_str());

    // set default values
    switch (type) {
        case Linea::Filters::NR_FILTER_BLEND:
            repr->setAttribute("mode", "normal");
            break;
        case Linea::Filters::NR_FILTER_COLORMATRIX:
            break;
        case Linea::Filters::NR_FILTER_COMPONENTTRANSFER:
            break;
        case Linea::Filters::NR_FILTER_COMPOSITE:
            break;
        case Linea::Filters::NR_FILTER_CONVOLVEMATRIX:
            repr->setAttribute("order", "3 3");
            repr->setAttribute("kernelMatrix", "0 0 0 0 0 0 0 0 0");
            break;
        case Linea::Filters::NR_FILTER_DIFFUSELIGHTING:
            break;
        case Linea::Filters::NR_FILTER_DISPLACEMENTMAP:
            break;
        case Linea::Filters::NR_FILTER_FLOOD:
            repr->setAttribute("flood-color", "#000000");
            repr->setAttribute("flood-opacity", "1");
            break;
        case Linea::Filters::NR_FILTER_GAUSSIANBLUR:
            repr->setAttribute("stdDeviation", "1");
            break;
        case Linea::Filters::NR_FILTER_IMAGE:
            break;
        case Linea::Filters::NR_FILTER_MERGE:
            break;
        case Linea::Filters::NR_FILTER_MORPHOLOGY:
            repr->setAttribute("radius", "1");
            break;
        case Linea::Filters::NR_FILTER_OFFSET:
            repr->setAttribute("dx", "0");
            repr->setAttribute("dy", "0");
            break;
        case Linea::Filters::NR_FILTER_SPECULARLIGHTING:
            break;
        case Linea::Filters::NR_FILTER_TILE:
            break;
        case Linea::Filters::NR_FILTER_TURBULENCE:
            break;
        default:
            break;
    }

    // set primitive as child of filter node
    //  XML tree being used directly while/where it shouldn't be...
    filter->appendChild(repr);
    Linea::GC::release(repr);

    // get corresponding object
    auto prim = cast<SPFilterPrimitive>(filter->document->getObjectByRepr(repr));

    g_assert(prim != nullptr);

    return prim;
}

/**
 * Creates a filter with blur primitive of specified radius for an item with the given matrix expansion, width and
 * height
 */
SPFilter* new_filter_gaussian_blur(SPDocument* document, gdouble radius, double expansion) {
    g_return_val_if_fail(document != nullptr, NULL);

    SPDefs* defs = document->getDefs();

    Linea::XML::Document* xml_doc = document->getReprDoc();

    // create a new filter
    Linea::XML::Node* repr;
    repr = xml_doc->createElement("svg:filter");
    repr->setAttribute("inkscape:uid", builtin_filter_uid(Linea::Filters::NR_FILTER_GAUSSIANBLUR).c_str());
    // repr->setAttribute("inkscape:collect", "always");

    /* Inkscape now supports both sRGB and linear color-interpolation-filters.
     * But, for the moment, keep sRGB as default value for new filters.
     * historically set to sRGB and doesn't require conversion between
     * filter cairo surfaces and other types of cairo surfaces. lp:1127103 */
    SPCSSAttr* css = sp_repr_css_attr_new();
    sp_repr_css_set_property(css, "color-interpolation-filters", "sRGB");
    sp_repr_css_change(repr, css, "style");
    sp_repr_css_attr_unref(css);

    // create feGaussianBlur node
    Linea::XML::Node* b_repr;
    b_repr = xml_doc->createElement("svg:feGaussianBlur");
    // b_repr->setAttribute("inkscape:collect", "always");

    double stdDeviation = radius;
    if (expansion != 0) stdDeviation /= expansion;

    // set stdDeviation attribute
    b_repr->setAttributeSvgDouble("stdDeviation", stdDeviation);

    // set feGaussianBlur as child of filter node
    repr->appendChild(b_repr);
    Linea::GC::release(b_repr);

    // Append the new filter node to defs
    defs->appendChild(repr);
    Linea::GC::release(repr);

    // get corresponding object
    auto f = cast<SPFilter>(document->getObjectByRepr(repr));
    auto b = cast<SPGaussianBlur>(document->getObjectByRepr(b_repr));

    g_assert(f != nullptr);
    g_assert(b != nullptr);

    return f;
}

/**
 * Creates a simple filter with a blend primitive and a blur primitive of specified radius for
 * an item with the given matrix expansion, width and height
 */
static SPFilter* new_filter_blend_gaussian_blur(SPDocument* document, const char* blendmode, gdouble radius,
                                                double expansion) {
    g_return_val_if_fail(document != nullptr, NULL);

    SPDefs* defs = document->getDefs();

    Linea::XML::Document* xml_doc = document->getReprDoc();

    // create a new filter
    Linea::XML::Node* repr;
    repr = xml_doc->createElement("svg:filter");
    repr->setAttribute("inkscape:uid", builtin_filter_uid(Linea::Filters::NR_FILTER_GAUSSIANBLUR).c_str());
    repr->setAttribute("inkscape:collect", "always");

    /* Inkscape now supports both sRGB and linear color-interpolation-filters.
     * But, for the moment, keep sRGB as default value for new filters.
     * historically set to sRGB and doesn't require conversion between
     * filter cairo surfaces and other types of cairo surfaces. lp:1127103 */
    SPCSSAttr* css = sp_repr_css_attr_new();
    sp_repr_css_set_property(css, "color-interpolation-filters", "sRGB");
    sp_repr_css_change(repr, css, "style");
    sp_repr_css_attr_unref(css);

    // Append the new filter node to defs
    defs->appendChild(repr);
    Linea::GC::release(repr);

    // get corresponding object
    auto f = cast<SPFilter>(document->getObjectByRepr(repr));
    // Gaussian blur primitive
    if (radius != 0) {
        // create feGaussianBlur node
        Linea::XML::Node* b_repr;
        b_repr = xml_doc->createElement("svg:feGaussianBlur");
        b_repr->setAttribute("inkscape:collect", "always");

        double stdDeviation = radius;
        if (expansion != 0) stdDeviation /= expansion;

        // set stdDeviation attribute
        b_repr->setAttributeSvgDouble("stdDeviation", stdDeviation);

        // set feGaussianBlur as child of filter node
        repr->appendChild(b_repr);
        Linea::GC::release(b_repr);

        auto b = cast<SPGaussianBlur>(document->getObjectByRepr(b_repr));
        g_assert(b != nullptr);
    }
    // Blend primitive
    if (strcmp(blendmode, "normal")) {
        Linea::XML::Node* b_repr;
        b_repr = xml_doc->createElement("svg:feBlend");
        b_repr->setAttribute("inkscape:collect", "always");
        b_repr->setAttribute("mode", blendmode);
        b_repr->setAttribute("in2", "BackgroundImage");

        // set feBlend as child of filter node
        repr->appendChild(b_repr);
        Linea::GC::release(b_repr);

        // Enable background image buffer for document
        Linea::XML::Node* root = b_repr->root();
        if (root->attribute("enable-background").missing()) {
            root->setAttribute("enable-background", "new");
        }

        auto b = cast<SPFeBlend>(document->getObjectByRepr(b_repr));
        g_assert(b != nullptr);
    }

    g_assert(f != nullptr);

    return f;
}

/**
 * Creates a simple filter for the given item with blend and blur primitives, using the
 * specified mode and radius, respectively
 */
SPFilter* new_filter_simple_from_item(SPDocument* document, SPItem* item, const char* mode, gdouble radius) {
    return new_filter_blend_gaussian_blur(document, mode, radius, item->i2dt_affine().descrim());
}

/**
 * Finds the item's blur filter, or nullptr if there is none. A filter
 * qualifies if it carries the built-in blur effect's 'inkscape:uid' or is
 * structurally a single feGaussianBlur primitive. A blur nested inside a
 * compound filter does not make that filter "the blur filter".
 */
static SPFilter* find_blur_filter(SPItem* item) {
    if (!item->style || !item->style->filter.set) {
        return nullptr;
    }
    SPFilter* single = nullptr;
    for (auto filter : item->style->filters()) {
        if (filter->filter_uid == builtin_filter_uid(Linea::Filters::NR_FILTER_GAUSSIANBLUR)) {
            return filter;
        }
        if (!single && filter_is_single_gaussian_blur(filter)) {
            single = filter;
        }
    }
    return single;
}

/**
 * Sets the radius of the first feGaussianBlur primitive inside `filter`,
 * appending one if the filter has none.
 * Should there be more references to modified filter, that filter is
 * duplicated, so that other elements referring that filter are not modified.
 */
static SPFilter* set_gaussian_blur_radius(SPDocument* document, SPItem* item, SPFilter* filter,
                                          gdouble radius) {
    Linea::XML::Document* xml_doc = document->getReprDoc();

    // If there are more users for this filter, duplicate it
    filter = ensure_unshared_filter(item, filter);
    if (!filter) return nullptr;

    // Determine the required standard deviation value
    Geom::Affine i2d(item->i2dt_affine());
    double expansion = i2d.descrim();
    double stdDeviation = radius;
    if (expansion != 0) stdDeviation /= expansion;

    // Set the filter effects area
    Linea::XML::Node* repr = filter->getRepr();
    // Search for gaussian blur primitives. If found, set the stdDeviation
    // of the first one and return.
    Linea::XML::Node* primitive = repr->firstChild();
    while (primitive) {
        if (strcmp("svg:feGaussianBlur", primitive->name()) == 0) {
            primitive->setAttributeSvgDouble("stdDeviation", stdDeviation);
            return filter;
        }
        primitive = primitive->next();
    }

    // If there were no gaussian blur primitives, create a new one

    // create feGaussianBlur node
    Linea::XML::Node* b_repr;
    b_repr = xml_doc->createElement("svg:feGaussianBlur");
    // b_repr->setAttribute("inkscape:collect", "always");

    // set stdDeviation attribute
    b_repr->setAttributeSvgDouble("stdDeviation", stdDeviation);

    // set feGaussianBlur as child of filter node
    filter->getRepr()->appendChild(b_repr);
    Linea::GC::release(b_repr);

    return filter;
}

/**
 * Modifies the gaussian blur applied to the item.
 * If the item has a blur filter — tagged with the blur effect's uid or
 * holding a lone feGaussianBlur — modify that blur's radius.
 * Otherwise create a new blur filter; a blur is never injected into an
 * existing (possibly compound) filter.
 * TODO: this should be made more generic, not just for blurs
 */
SPFilter* modify_filter_gaussian_blur_from_item(SPDocument* document, SPItem* item, gdouble radius) {
    SPFilter* filter = find_blur_filter(item);
    if (!filter) {
        // The item has no blur filter of its own (no filters at all, a broken
        // href, or only compound filters) — add one as its own element.
        return new_filter_simple_from_item(document, item, "normal", radius);
    }

    return set_gaussian_blur_radius(document, item, filter, radius);
}

SPFilter* modify_filter_gaussian_blur_on_filter(SPDocument* document, SPItem* item, SPFilter* filter,
                                                gdouble radius) {
    if (!item || !filter) return nullptr;
    return set_gaussian_blur_radius(document, item, filter, radius);
}

void remove_filter(SPObject* item, bool recursive) {
    SPCSSAttr* css = sp_repr_css_attr_new();
    sp_repr_css_unset_property(css, "filter");
    if (recursive) {
        sp_repr_css_change_recursive(item->getRepr(), css, "style");
    } else {
        sp_repr_css_change(item->getRepr(), css, "style");
    }
    sp_repr_css_attr_unref(css);
}

/**
 * Writes the item's 'filter' property from the given list of urls.
 */
static void set_filter_list_style(SPObject* item, Glib::ustring const& value) {
    SPCSSAttr* css = sp_repr_css_attr_new();
    if (value.empty()) {
        sp_repr_css_unset_property(css, "filter");
    } else {
        sp_repr_css_set_property(css, "filter", value.c_str());
    }
    sp_repr_css_change(item->getRepr(), css, "style");
    sp_repr_css_attr_unref(css);
}

/**
 * Rebuilds the 'filter' property value from the item's filter list, applying
 * a transform to each slot. `keep` decides whether a slot is retained and
 * `substitute` optionally replaces the referenced filter.
 */
static Glib::ustring filter_list_value(SPItem* item,
                                       std::function<bool(SPFilter*)> keep,
                                       SPFilter* old_filter = nullptr,
                                       SPFilter* new_filter = nullptr) {
    Glib::ustring value;
    for (size_t slot = 0; slot < item->style->getFilterCount(); ++slot) {
        auto filter = item->style->getFilter(slot);
        if (filter && !keep(filter)) {
            continue;
        }
        if (!value.empty()) {
            value += " ";
        }
        if (filter == old_filter && new_filter) {
            value += "url(#";
            value += new_filter->getId();
            value += ")";
        } else if (filter) {
            value += item->style->getFilterURI(slot)->cssStr();
        } else {
            value += "none";
        }
    }
    return value;
}

void remove_filter_url(SPItem* item, SPFilter* filter) {
    if (!item->style || !item->style->filter.set) {
        return;
    }
    set_filter_list_style(item, filter_list_value(item, [filter](SPFilter* f) { return f != filter; }));
}

void append_filter_url(SPItem* item, SPFilter* filter) {
    Glib::ustring value = filter_list_value(item, [](SPFilter*) { return true; });
    if (!value.empty()) {
        value += " ";
    }
    value += "url(#";
    value += filter->getId();
    value += ")";
    set_filter_list_style(item, value);
}

void replace_filter_url(SPItem* item, SPFilter* old_filter, SPFilter* new_filter) {
    set_filter_list_style(item, filter_list_value(item, [](SPFilter*) { return true; }, old_filter, new_filter));
}

void remove_hidder_filter(SPObject* item) {
    if (!item->style || !item->style->filter.set) {
        return;
    }
    for (auto filter : item->style->filters()) {
        if (filter->getId() && !Glib::ustring(filter->getId()).rfind("selectable_hidder_filter", 0)) {
            remove_filter_url(cast<SPItem>(item), filter);
            return;
        }
    }
}

bool has_hidder_filter(const SPObject* item) {
    if (!item->style || !item->style->filter.set) {
        return false;
    }
    for (auto filter : item->style->filters()) {
        if (filter->getId() && !Glib::ustring(filter->getId()).rfind("selectable_hidder_filter", 0)) {
            return true;
        }
    }
    return false;
}

/**
 * Removes the first feGaussianBlur from the filter attached to given item.
 * Should this leave us with an empty filter, remove that filter.
 */
/* TODO: the removed filter primitive may had had a named result image, so
 * after removing, the filter may be in erroneous state, this situation should
 * be handled gracefully */
bool remove_filter_gaussian_blur(SPObject* item) {
    bool changed = false;

    if (item->style && item->style->filter.set) {
        for (auto filter : item->style->filters()) {
            // Search for the first blur primitive and remove it. (if found)
            Linea::XML::Node* repr = filter->getRepr();
            Linea::XML::Node* primitive = repr->firstChild();
            while (primitive) {
                if (strcmp("svg:feGaussianBlur", primitive->name()) == 0) {
                    sp_repr_unparent(primitive);
                    changed = true;
                    break;
                }
                primitive = primitive->next();
            }

            // If there are no more primitives left in this filter, discard it.
            if (repr->childCount() == 0) {
                remove_filter_url(cast<SPItem>(item), filter);
                changed = true;
            }
            if (changed) {
                break;
            }
        }
    }

    return changed;
}

/**
 * Removes blend primitive from the filter attached to given item.
 * Get if the filter have a < 1.0 blending filter and if it remove it
 * @params: the item to remove filtered blend
 */
/* TODO: the removed filter primitive may had had a named result image, so
 * after removing, the filter may be in erroneous state, this situation should
 * be handled gracefully */
void remove_filter_legacy_blend(SPObject* item) {
    if (!item) {
        return;
    }
    if (item->style && item->style->filter.set) {
        // removing a filter re-parses the style, so collect the filters to
        // remove first rather than mutating the list while iterating it
        std::vector<SPFilter*> to_remove;
        for (auto filter : item->style->filters()) {
            // Search for the first blur primitive and remove it. (if found)
            size_t blurcount = 0;
            size_t blendcount = 0;
            size_t total = 0;
            // determine whether filter is simple (blend and/or blur) or complex
            SPFeBlend* blend = nullptr;
            for (auto& primitive_obj : filter->children) {
                auto primitive = cast<SPFilterPrimitive>(&primitive_obj);
                if (primitive) {
                    if (is<SPFeBlend>(primitive)) {
                        blend = cast<SPFeBlend>(primitive);
                        ++blendcount;
                    }
                    if (is<SPGaussianBlur>(primitive)) {
                        ++blurcount;
                    }
                    ++total;
                }
            }
            if (blend && total == 2 && blurcount == 1) {
                blend->deleteObject(true);
            } else if (total == 1 && blurcount != 1) {
                to_remove.push_back(filter);
            }
        }
        for (auto filter : to_remove) {
            remove_filter_url(cast<SPItem>(item), filter);
        }
    }
}

/**
 * Get if the filter have a < 1.0 blending filter
 * @params: the item to get filtered blend
 */
SPBlendMode filter_get_legacy_blend(SPObject* item) {
    auto blend = SP_CSS_BLEND_NORMAL;
    if (!item) {
        return blend;
    }
    if (item->style && item->style->filter.set) {
        for (auto filter : item->style->filters()) {
            // Search for the first blur primitive and remove it. (if found)
            size_t blurcount = 0;
            size_t blendcount = 0;
            size_t total = 0;
            // determine whether filter is simple (blend and/or blur) or complex
            for (auto& primitive_obj : filter->children) {
                auto primitive = cast<SPFilterPrimitive>(&primitive_obj);
                if (primitive) {
                    auto spblend = cast<SPFeBlend>(primitive);
                    if (spblend) {
                        ++blendcount;
                        blend = spblend->get_blend_mode();
                    }
                    if (is<SPGaussianBlur>(primitive)) {
                        ++blurcount;
                    }
                    ++total;
                }
            }
            if ((blend && total == 2 && blurcount == 1) || total == 1) {
                return blend;
            }
        }
    }
    return SP_CSS_BLEND_NORMAL;
}

bool filter_is_single_gaussian_blur(SPFilter* filter) {
    return (filter->children.size() == 1 && is<SPGaussianBlur>(&filter->children.front()));
}

double get_single_gaussian_blur_radius(SPFilter* filter) {
    if (filter->children.size() == 1 && is<SPGaussianBlur>(&filter->children.front())) {
        auto gb = cast<SPGaussianBlur>(filter->firstChild());
        double x = gb->get_std_deviation().getNumber();
        double y = gb->get_std_deviation().getOptNumber();
        if (x > 0 && y > 0) {
            return MAX(x, y);
        }
        return x;
    }
    return 0.0;
}

static bool _set_blend_mode(SPItem* item, SPBlendMode blend_mode, bool clear) {
    if (!item || !item->style) {
        return false;
    }
    auto& style = item->style;

    bool change_blend = (style->mix_blend_mode.set ? style->mix_blend_mode.value : SP_CSS_BLEND_NORMAL) != blend_mode;
    // < 1.0 filter based blend removal
    if (!style->mix_blend_mode.set && style->filter.set && style->getFilter()) {
        remove_filter_legacy_blend(item);
    }
    if (clear) {
        change_blend = change_blend || style->mix_blend_mode.set;
        style->mix_blend_mode.clear();
    } else {
        style->mix_blend_mode.set = true;
        if (style->isolation.value == SP_CSS_ISOLATION_ISOLATE) {
            style->mix_blend_mode.value = SP_CSS_BLEND_NORMAL;
        } else {
            style->mix_blend_mode.value = blend_mode;
        }
    }

    if (change_blend) { // we do blend so we need to update display style
        item->updateRepr(SP_OBJECT_WRITE_NO_CHILDREN | SP_OBJECT_WRITE_EXT);
    }

    return change_blend;
}

bool set_blend_mode(SPItem* item, SPBlendMode blend_mode) {
    return _set_blend_mode(item, blend_mode, false);
}

bool clear_blend_mode(SPItem* item) {
    return _set_blend_mode(item, SP_CSS_BLEND_NORMAL, true);
}

constexpr double BLUR_MULTIPLIER = 4.0;

bool modify_filter_gaussian_blur_amount(SPItem* item, double amount) {
    if (!item) return false;

    double radius = 0;
    if (Geom::OptRect bbox = item->desktopGeometricBounds()) {
        double perimeter = bbox->dimensions()[Geom::X] +
                           bbox->dimensions()[Geom::Y]; // fixme: this is only half the perimeter, is that correct?
        double blur_value = amount / 100.0;
        radius = blur_value * blur_value * perimeter / BLUR_MULTIPLIER;
    }
    // if (!radius) return false;

    SPFilter* filter = modify_filter_gaussian_blur_from_item(item->document, item, radius);
    filter->update_filter_region(item);
    if (item->style && !item->style->hasFilter(filter)) {
        append_filter_url(item, filter);
    }
    return true;
}

/**
 * Same as modify_filter_gaussian_blur_amount, but edits the blur inside the
 * given filter element specifically — used when an item's filter list holds
 * more than one blur-capable filter and each is edited independently.
 */
bool modify_filter_gaussian_blur_amount_on_filter(SPItem* item, SPFilter* filter, double amount) {
    if (!item || !filter) return false;

    double radius = 0;
    if (Geom::OptRect bbox = item->desktopGeometricBounds()) {
        double perimeter = bbox->dimensions()[Geom::X] +
                           bbox->dimensions()[Geom::Y]; // fixme: this is only half the perimeter, is that correct?
        double blur_value = amount / 100.0;
        radius = blur_value * blur_value * perimeter / BLUR_MULTIPLIER;
    }

    SPFilter* target = modify_filter_gaussian_blur_on_filter(item->document, item, filter, radius);
    if (!target) return false;
    target->update_filter_region(item);
    return true;
}
