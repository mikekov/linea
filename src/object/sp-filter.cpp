// SPDX-License-Identifier: GPL-2.0-or-later
/** \file
 * SVG <filter> implementation.
 */
/*
 * Authors:
 *   Hugo Rodrigues <haa.rodrigues@gmail.com>
 *   Niko Kiirala <niko@kiirala.com>
 *   Jon A. Cruz <jon@joncruz.org>
 *   Abhishek Sharma
 *
 * Copyright (C) 2006,2007 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "sp-filter.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <unordered_map>
#include <utility>
#include <vector>
#include <glibmm.h>
#include <2geom/transforms.h>

#include "attributes.h"
#include "bad-uri-exception.h"
#include "display/drawing-item.h"
#include "display/nr-filter.h"
#include "display/nr-filter-primitive.h"
#include "display/nr-filter-units.h"
#include "document.h"
#include "filters/blend.h"
#include "filters/colormatrix.h"
#include "filters/componenttransfer.h"
#include "filters/componenttransfer-funcnode.h"
#include "filters/composite.h"
#include "filters/dropshadow.h"
#include "filters/gaussian-blur.h"
#include "filters/merge.h"
#include "filters/mergenode.h"
#include "filters/morphology.h"
#include "filters/offset.h"
#include "filters/slot-resolver.h"
#include "filters/sp-filter-primitive.h"
#include "sp-filter-reference.h"
#include "uri.h"
#include "xml/href-attribute-helper.h"

SPFilter::SPFilter()
    : filterUnits(SP_FILTER_UNITS_OBJECTBOUNDINGBOX)
    , filterUnits_set(false)
    , primitiveUnits(SP_FILTER_UNITS_USERSPACEONUSE)
    , primitiveUnits_set(false) {
    href = std::make_unique<SPFilterReference>(this);

    // Gets called when the filter is (re)attached to another filter.
    href->changedSignal().connect([this](SPObject* old_ref, SPObject* ref) {
        if (old_ref) {
            modified_connection.disconnect();
        }

        if (is<SPFilter>(ref) && ref != this) {
            modified_connection =
                ref->connectModified([this](SPObject*, unsigned) { requestModified(SP_OBJECT_MODIFIED_FLAG); });
        }

        requestModified(SP_OBJECT_MODIFIED_FLAG);
    });

    x = 0;
    y = 0;
    width = 0;
    height = 0;
    auto_region = true;
}

SPFilter::~SPFilter() = default;

void SPFilter::build(SPDocument* document, Linea::XML::Node* repr) {
    // Read values of key attributes from XML nodes into object.
    readAttr(SPAttr::STYLE); // struct not derived from SPItem, we need to do this ourselves.
    readAttr(SPAttr::FILTERUNITS);
    readAttr(SPAttr::PRIMITIVEUNITS);
    readAttr(SPAttr::X);
    readAttr(SPAttr::Y);
    readAttr(SPAttr::WIDTH);
    readAttr(SPAttr::HEIGHT);
    readAttr(SPAttr::AUTO_REGION);
    readAttr(SPAttr::FILTERRES);
    readAttr(SPAttr::FILTER_UID);
    readAttr(SPAttr::XLINK_HREF);
    _refcount = 0;

    SPObject::build(document, repr);

    document->addResource("filter", this);
}

void SPFilter::release() {
    document->removeResource("filter", this);

    if (href) {
        modified_connection.disconnect();
        href->detach();
        href.reset();
    }

    SPObject::release();
}

void SPFilter::set(SPAttr key, const char* value) {
    switch (key) {
        case SPAttr::FILTERUNITS:
            if (value) {
                if (!std::strcmp(value, "userSpaceOnUse")) {
                    filterUnits = SP_FILTER_UNITS_USERSPACEONUSE;
                } else {
                    filterUnits = SP_FILTER_UNITS_OBJECTBOUNDINGBOX;
                }
                filterUnits_set = true;
            } else {
                filterUnits = SP_FILTER_UNITS_OBJECTBOUNDINGBOX;
                filterUnits_set = false;
            }
            requestModified(SP_OBJECT_MODIFIED_FLAG);
            break;
        case SPAttr::PRIMITIVEUNITS:
            if (value) {
                if (!std::strcmp(value, "objectBoundingBox")) {
                    primitiveUnits = SP_FILTER_UNITS_OBJECTBOUNDINGBOX;
                } else {
                    primitiveUnits = SP_FILTER_UNITS_USERSPACEONUSE;
                }
                primitiveUnits_set = true;
            } else {
                primitiveUnits = SP_FILTER_UNITS_USERSPACEONUSE;
                primitiveUnits_set = false;
            }
            requestModified(SP_OBJECT_MODIFIED_FLAG);
            break;
        case SPAttr::X:
            x.readOrUnset(value);
            requestModified(SP_OBJECT_MODIFIED_FLAG);
            break;
        case SPAttr::Y:
            y.readOrUnset(value);
            requestModified(SP_OBJECT_MODIFIED_FLAG);
            break;
        case SPAttr::WIDTH:
            width.readOrUnset(value);
            requestModified(SP_OBJECT_MODIFIED_FLAG);
            break;
        case SPAttr::HEIGHT:
            height.readOrUnset(value);
            requestModified(SP_OBJECT_MODIFIED_FLAG);
            break;
        case SPAttr::AUTO_REGION:
            auto_region = !value || std::strcmp(value, "false");
            requestModified(SP_OBJECT_MODIFIED_FLAG);
            break;
        case SPAttr::FILTERRES:
            filterRes.set(value);
            requestModified(SP_OBJECT_MODIFIED_FLAG);
            break;
        case SPAttr::FILTER_UID:
            filter_uid = value ? value : "";
            break;
        case SPAttr::XLINK_HREF:
            if (value) {
                try {
                    href->attach(Linea::URI(value));
                } catch (const Linea::BadURIException& e) {
                    g_warning("%s", e.what());
                    href->detach();
                }
            } else {
                href->detach();
            }
            break;
        default:
            // See if any parents need this value.
            SPObject::set(key, value);
            break;
    }
}

/**
 * Returns the number of references to the filter.
 */
unsigned SPFilter::getRefCount() {
    // NOTE: this is currently updated by sp_style_filter_ref_changed() in style.cpp
    return _refcount;
}

void SPFilter::update(SPCtx* ctx, unsigned flags) {
    const auto cflags = cascade_flags(flags);

    ensure_slots();

    if (flags & (SP_OBJECT_MODIFIED_FLAG | SP_OBJECT_CHILD_MODIFIED_FLAG | SP_OBJECT_STYLE_MODIFIED_FLAG |
                 SP_OBJECT_VIEWPORT_MODIFIED_FLAG)) {
        auto ictx = static_cast<SPItemCtx*>(ctx);

        // Do here since we know viewport (Bounding box case handled during rendering)
        // Note: This only works for root viewport since this routine is not called after
        // setting a new viewport. A true fix requires a strategy like SPItemView or SPMarkerView.
        if (filterUnits == SP_FILTER_UNITS_USERSPACEONUSE) {
            calcDimsFromParentViewport(ictx, true);
        }
    }

    // Update filter primitives in order to update filter primitive area
    for (auto& c : children) {
        if (cflags || (c.uflags & (SP_OBJECT_MODIFIED_FLAG | SP_OBJECT_CHILD_MODIFIED_FLAG))) {
            c.updateDisplay(ctx, cflags);
        }
    }

    SPObject::update(ctx, flags);
}

void SPFilter::modified(unsigned flags) {
    const auto cflags = cascade_flags(flags);

    // We are not an LPE, do not update filter regions on load.
    if (flags & (SP_OBJECT_MODIFIED_FLAG | SP_OBJECT_CHILD_MODIFIED_FLAG)) {
        update_filter_all_regions();
    }

    for (auto& c : children) {
        if (cflags || (c.mflags & (SP_OBJECT_MODIFIED_FLAG | SP_OBJECT_CHILD_MODIFIED_FLAG))) {
            c.emitModified(cflags);
        }
    }

    for (auto& v : views) {
        v.item->setFilterRenderer(v.slot, build_renderer(v.item));
    }
}

Linea::XML::Node* SPFilter::write(Linea::XML::Document* doc, Linea::XML::Node* repr, unsigned flags) {
    // Original from sp-item-group.cpp
    if (flags & SP_OBJECT_WRITE_BUILD) {
        if (!repr) {
            repr = doc->createElement("svg:filter");
        }

        std::vector<Linea::XML::Node*> l;
        for (auto& child : children) {
            auto crepr = child.updateRepr(doc, nullptr, flags);
            if (crepr) {
                l.push_back(crepr);
            }
        }

        for (auto i = l.rbegin(); i != l.rend(); ++i) {
            repr->addChild(*i, nullptr);
            Linea::GC::release(*i);
        }
    } else {
        for (auto& child : children) {
            child.updateRepr(flags);
        }
    }

    if ((flags & SP_OBJECT_WRITE_ALL) || filterUnits_set) {
        switch (filterUnits) {
            case SP_FILTER_UNITS_USERSPACEONUSE:
                repr->setAttribute("filterUnits", "userSpaceOnUse");
                break;
            default:
                repr->setAttribute("filterUnits", "objectBoundingBox");
                break;
        }
    }

    if ((flags & SP_OBJECT_WRITE_ALL) || primitiveUnits_set) {
        switch (primitiveUnits) {
            case SP_FILTER_UNITS_OBJECTBOUNDINGBOX:
                repr->setAttribute("primitiveUnits", "objectBoundingBox");
                break;
            default:
                repr->setAttribute("primitiveUnits", "userSpaceOnUse");
                break;
        }
    }

    if (x._set) {
        repr->setAttributeSvgDouble("x", x.computed);
    } else {
        repr->removeAttribute("x");
    }

    if (y._set) {
        repr->setAttributeSvgDouble("y", y.computed);
    } else {
        repr->removeAttribute("y");
    }

    if (width._set) {
        repr->setAttributeSvgDouble("width", width.computed);
    } else {
        repr->removeAttribute("width");
    }

    if (height._set) {
        repr->setAttributeSvgDouble("height", height.computed);
    } else {
        repr->removeAttribute("height");
    }

    if (filterRes.getNumber() >= 0) {
        auto tmp = filterRes.getValueString();
        repr->setAttribute("filterRes", tmp);
    } else {
        repr->removeAttribute("filterRes");
    }

    if (!filter_uid.empty()) {
        repr->setAttribute("inkscape:uid", filter_uid.c_str());
    } else {
        repr->removeAttribute("inkscape:uid");
    }

    if (href->getURI()) {
        auto uri_string = href->getURI()->str();
        auto href_key = Linea::getHrefAttribute(*repr).first;
        repr->setAttributeOrRemoveIfEmpty(href_key, uri_string);
    }

    SPObject::write(doc, repr, flags);

    return repr;
}

/**
 * Update the filter's region based on its detectable href links
 *
 * Automatic region only updated if auto_region is false
 * and filterUnits is not UserSpaceOnUse
 */
void SPFilter::update_filter_all_regions() {
    if (!auto_region || filterUnits == SP_FILTER_UNITS_USERSPACEONUSE) {
        return;
    }

    // Combine all items into one region for updating.
    Geom::OptRect opt_r;
    for (auto& obj : hrefList) {
        auto item = cast<SPItem>(obj);
        opt_r.unionWith(get_automatic_filter_region(item));
    }
    if (opt_r) {
        Geom::Rect region = *opt_r;
        set_filter_region(region.left(), region.top(), region.width(), region.height());
    }
}

/**
 * Update the filter region based on the object's bounding box
 *
 * @param item - The item whose coords are used as the basis for the area.
 */
void SPFilter::update_filter_region(SPItem* item) {
    if (!auto_region || filterUnits == SP_FILTER_UNITS_USERSPACEONUSE) {
        return; // No adjustment for dead box
    }

    auto region = get_automatic_filter_region(item);

    // Set the filter region into this filter object
    set_filter_region(region.left(), region.top(), region.width(), region.height());
}

/**
 * Generate a filter region based on the item and return it.
 *
 * @param item - The item whose coords are used as the basis for the area.
 */
Geom::Rect SPFilter::get_automatic_filter_region(const SPItem* item) const {
    // Calling bbox instead of visualBound() avoids re-requesting filter regions
    Geom::OptRect v_box = item->bbox(Geom::identity(), SPItem::VISUAL_BBOX);
    Geom::OptRect g_box = item->bbox(Geom::identity(), SPItem::GEOMETRIC_BBOX);
    if (!v_box || !g_box) {
        return Geom::Rect(); // No adjustment for dead box
    }

    // Because the filter box is in geometric bounding box units, it must ALSO
    // take account of the visualBox, so even if the filter does NOTHING to the
    // size of an object, we must add the difference between the geometric and
    // visual boxes ourselves or find them cut off by renderers of all kinds.
    Geom::Rect inbox = *g_box;
    Geom::Rect outbox = *v_box;
    for (auto& primitive_obj : children) {
        auto primitive = cast<SPFilterPrimitive>(&primitive_obj);
        if (primitive) {
            // Update the region with the primitive's options
            outbox = primitive->calculate_region(outbox);

            // NOTE: a composite's output may be bounded by an input (e.g.
            // 'atop' clipped to SourceGraphic for inner shadows), but the
            // filter region must still cover the *inputs'* needs — the blur
            // feeding it needs room to spread past the source's edges, or the
            // silhouette stays sharp and the shadow renders wrong. Do not
            // shrink the region here.
        }
    }

    // Include the original visual bounding-box in the result
    outbox.unionWith(v_box);
    // Scale outbox to width/height scale of input, this scales the geometric
    // into the visual bounding box requiring any changes to it to re-run this.
    outbox *= Geom::Translate(-inbox.left(), -inbox.top());
    outbox *= Geom::Scale(1.0 / inbox.width(), 1.0 / inbox.height());
    return outbox;
}

static bool preserves_transparent_alpha(const SPFeComponentTransfer& transfer) {
    using namespace Linea::Filters;
    const SPFeFuncNode* alpha = nullptr;
    for (const auto& child : transfer.children) {
        if (auto node = cast<SPFeFuncNode>(&child); node && node->channel == SPFeFuncNode::A) {
            alpha = node;
        }
    }
    if (!alpha) return true;

    double value = 0;
    switch (alpha->type) {
        case COMPONENTTRANSFER_TYPE_TABLE:
        case COMPONENTTRANSFER_TYPE_DISCRETE:
            value = alpha->tableValues.empty() ? 0 : alpha->tableValues.front();
            break;
        case COMPONENTTRANSFER_TYPE_LINEAR:
            value = alpha->intercept;
            break;
        case COMPONENTTRANSFER_TYPE_GAMMA:
            value = alpha->amplitude * std::pow(0.0, alpha->exponent) + alpha->offset;
            break;
        default:
            break;
    }
    return std::isfinite(value) && value <= 0;
}

Geom::OptRect SPFilter::output_bounds(const Geom::OptRect& source, const Geom::Rect& item_bbox,
                                    const Geom::Rect& filter_region) {
    using namespace Linea::Filters;
    if (filter_region.width() <= 0 || filter_region.height() <= 0) return {};

    ensure_slots();
    FilterUnits units(filterUnits, primitiveUnits);
    units.set_item_bbox(item_bbox);
    units.set_filter_area(filter_region);
    const auto scale = primitiveUnits == SP_FILTER_UNITS_OBJECTBOUNDINGBOX ? item_bbox.dimensions() : Geom::Point(1, 1);
    std::unordered_map<int, Geom::OptRect> results;
    Geom::OptRect previous = source;
    bool has_primitives = false;
    const auto input_bounds = [&](int slot) -> Geom::OptRect {
        if (slot == NR_FILTER_SOURCEGRAPHIC || slot == NR_FILTER_SOURCEALPHA) {
            return source;
        }
        if (slot == NR_FILTER_SLOT_NOT_SET) {
            return previous;
        }
        if (auto it = results.find(slot); it != results.end()) {
            return it->second;
        }
        return filter_region;
    };

    for (const auto& child : children) {
        auto primitive = cast<SPFilterPrimitive>(&child);
        if (!primitive) continue;

        has_primitives = true;
        FilterPrimitive subregion;
        subregion.set_subregion(primitive->x, primitive->y, primitive->width, primitive->height);
        Geom::OptRect region = subregion.filter_primitive_area(units);
        region.intersectWith(filter_region);
        if (region && (region->width() <= 0 || region->height() <= 0)) {
            region.reset();
        }
        auto first = input_bounds(primitive->get_in());
        Geom::OptRect output = region;
        if (auto composite = cast<SPFeComposite>(primitive)) {
            auto second = input_bounds(composite->get_in2());
            switch (composite->get_composite_operator()) {
                case COMPOSITE_IN:
                    output = first;
                    output.intersectWith(second);
                    break;
                case COMPOSITE_OUT:
                    output = first;
                    break;
                case COMPOSITE_ATOP:
                    output = second;
                    break;
                case COMPOSITE_ARITHMETIC: {
                    const auto k = composite->get_arithmetic_coefficients();
                    if (k[3] > 0 || !std::all_of(k.begin(), k.end(), [](double v) { return std::isfinite(v); })) {
                        break;
                    }
                    output.reset();
                    if (k[0] > 0) {
                        auto overlap = first;
                        overlap.intersectWith(second);
                        output.unionWith(overlap);
                    }
                    if (k[1] > 0) {
                        output.unionWith(first);
                    }
                    if (k[2] > 0) {
                        output.unionWith(second);
                    }
                    break;
                }
                default:
                    output = first;
                    output.unionWith(second);
                    break;
            }
        } else if (auto blend = cast<SPFeBlend>(primitive)) {
            output = first;
            output.unionWith(input_bounds(blend->get_in2()));
        } else if (auto merge = cast<SPFeMerge>(primitive)) {
            output.reset();
            for (const auto& child : merge->children) {
                if (auto node = cast<SPFeMergeNode>(&child)) {
                    output.unionWith(input_bounds(node->get_in()));
                }
            }
        } else if (auto matrix = cast<SPFeColorMatrix>(primitive)) {
            const auto& values = matrix->get_values();
            if (matrix->get_type() != COLORMATRIX_MATRIX || values.size() < 20 ||
                (std::isfinite(values[19]) && values[19] <= 0)) {
                output = first;
            }
        } else if (auto transfer = cast<SPFeComponentTransfer>(primitive)) {
            if (preserves_transparent_alpha(*transfer)) {
                output = first;
            }
        } else if (auto offset = cast<SPFeOffset>(primitive)) {
            output = first;
            if (output) {
                const auto delta = offset->get_offset();
                *output *= Geom::Translate(delta.x() * scale.x(), delta.y() * scale.y());
            }
        } else if (auto morphology = cast<SPFeMorphology>(primitive)) {
            output = first;
            if (output && morphology->get_operator() == MORPHOLOGY_OPERATOR_DILATE) {
                const auto& radius = morphology->get_radius();
                const double rx = std::abs(radius.getNumber());
                const double ry = std::abs(radius.getOptNumber(true));
                output->expandBy(rx * scale.x(), ry * scale.y());
            }
        } else if (auto blur = cast<SPGaussianBlur>(primitive)) {
            const auto& deviation = blur->get_std_deviation();
            output = first;
            if (output) {
                // Same kernel support as FilterGaussian::area_enlarge (3 * stdDeviation).
                const double dx = std::ceil(std::abs(deviation.getNumber()) * 3.0) * scale.x();
                const double dy = std::ceil(std::abs(deviation.getOptNumber(true)) * 3.0) * scale.y();
                output->expandBy(dx, dy);
            }
        } else if (is<SPFeDropShadow>(primitive) && !first) {
            output.reset();
        }
        output.intersectWith(region);
        if (output && (output->width() <= 0 || output->height() <= 0)) {
            output.reset();
        }
        previous = output;
        if (primitive->get_out() != NR_FILTER_SLOT_NOT_SET) {
            results.insert_or_assign(primitive->get_out(), output);
        }
    }
    return has_primitives ? previous : Geom::OptRect();
}

/**
 * Set the filter region attributes from a bounding box
 */
void SPFilter::set_filter_region(double x, double y, double width, double height) {
    if (width != 0 && height != 0) {
        // TODO: set it in UserSpaceOnUse instead?
        auto repr = getRepr();
        repr->setAttributeSvgDouble("x", x);
        repr->setAttributeSvgDouble("y", y);
        repr->setAttributeSvgDouble("width", width);
        repr->setAttributeSvgDouble("height", height);
    }
}

/**
 * Check each filter primitive for conflicts with this object.
 */
bool SPFilter::valid_for(const SPObject* obj) const {
    for (auto& primitive_obj : children) {
        auto primitive = cast<SPFilterPrimitive>(&primitive_obj);
        if (primitive && !primitive->valid_for(obj)) {
            return false;
        }
    }
    return true;
}

void SPFilter::child_added(Linea::XML::Node* child, Linea::XML::Node* ref) {
    SPObject::child_added(child, ref);

    if (auto f = cast<SPFilterPrimitive>(get_child_by_repr(child))) {
        for (auto& v : views) {
            f->show(v.item);
        }
    }

    invalidate_slots();
}

void SPFilter::remove_child(Linea::XML::Node* child) {
    if (auto f = cast<SPFilterPrimitive>(get_child_by_repr(child))) {
        for (auto& v : views) {
            f->hide(v.item);
        }
    }

    SPObject::remove_child(child);

    invalidate_slots();
}

void SPFilter::order_changed(Linea::XML::Node* child, Linea::XML::Node* old_repr, Linea::XML::Node* new_repr) {
    SPObject::order_changed(child, old_repr, new_repr);
    invalidate_slots();
}

void SPFilter::invalidate_slots() {
    if (!slots_valid) return;
    slots_valid = false;
    requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
}

void SPFilter::ensure_slots() {
    if (slots_valid) return;
    slots_valid = true;

    SlotResolver resolver;

    for (auto& c : children) {
        if (auto prim = cast<SPFilterPrimitive>(&c)) {
            prim->resolve_slots(resolver);
        }
    }
}

std::unique_ptr<Linea::Filters::Filter> SPFilter::build_renderer(Linea::DrawingItem* item) {
    auto nr_filter = std::make_unique<Linea::Filters::Filter>(primitive_count());

    ensure_slots();

    nr_filter->set_filter_units(filterUnits);
    nr_filter->set_primitive_units(primitiveUnits);
    nr_filter->set_x(x);
    nr_filter->set_y(y);
    nr_filter->set_width(width);
    nr_filter->set_height(height);

    if (filterRes.getNumber() >= 0) {
        if (filterRes.getOptNumber() >= 0) {
            nr_filter->set_resolution(filterRes.getNumber(), filterRes.getOptNumber());
        } else {
            nr_filter->set_resolution(filterRes.getNumber());
        }
    }

    nr_filter->clear_primitives();
    for (auto& primitive_obj : children) {
        if (auto primitive = cast<SPFilterPrimitive>(&primitive_obj)) {
            nr_filter->add_primitive(primitive->build_renderer(item));
        }
    }

    return nr_filter;
}

int SPFilter::primitive_count() const {
    int count = 0;

    for (const auto& primitive_obj : children) {
        if (is<SPFilterPrimitive>(&primitive_obj)) {
            count++;
        }
    }

    return count;
}

Glib::ustring SPFilter::get_new_result_name() const {
    int largest = 0;

    for (const auto& primitive_obj : children) {
        if (is<SPFilterPrimitive>(&primitive_obj)) {
            auto repr = primitive_obj.getRepr();
            auto result = repr->attribute("result").data();
            if (result) {
                int index;
                if (std::sscanf(result, "result%5d", &index) == 1) {
                    if (index > largest) {
                        largest = index;
                    }
                }
            }
        }
    }

    return "result" + Glib::Ascii::dtostr(largest + 1);
}

void SPFilter::show(Linea::DrawingItem* item, size_t slot) {
    views.push_back({item, slot});

    for (auto& c : children) {
        if (auto f = cast<SPFilterPrimitive>(&c)) {
            f->show(item);
        }
    }

    item->setFilterRenderer(slot, build_renderer(item));
}

void SPFilter::hide(Linea::DrawingItem* item, size_t slot) {
    auto it = std::find_if(views.begin(), views.end(),
                           [item, slot](auto& v) { return v.item == item && v.slot == slot; });
    assert(it != views.end());
    views.erase(it);

    for (auto& c : children) {
        if (auto f = cast<SPFilterPrimitive>(&c)) {
            f->hide(item);
        }
    }

    item->setFilterRenderer(slot, nullptr);
}
