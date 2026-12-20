// SPDX-License-Identifier: GPL-2.0-or-later

#include "object-colors.h"

#include <algorithm>
#include <unordered_set>
#include <glibmm/i18n.h>

#include "document-undo.h"
#include "document.h"
#include "gradient-chemistry.h"
#include "object/sp-gradient.h"
#include "object/sp-image.h"
#include "object/sp-line.h"
#include "object/sp-linear-gradient.h"
#include "object/sp-marker.h"
#include "object/sp-mask.h"
#include "object/sp-mesh-gradient.h"
#include "object/sp-pattern.h"
#include "object/sp-radial-gradient.h"
#include "object/sp-shape.h"
#include "object/sp-stop.h"
#include "object/sp-use.h"
#include "selection.h"
#include "style-helpers.h"
#include "style.h"

namespace Inkscape {

namespace {

// A paint read from a style: a Swatch when it was written as a var() reference
// whose custom property is defined by the document, its resolved color
// otherwise.
Linea::FlatColor flat_of(const SPIPaint& paint, SPDocument* document) {
    if (auto var = paint.cssVarValue()) {
        if (auto name = Css::parse_css_var(var->raw())) {
            if (auto swatch = document ? document->findSwatch(*name) : nullptr) {
                return *swatch;
            }
        }
    }
    return paint.getColor();
}

// A stop's paint: var() swatch, or the stop color with bundled opacity.
Linea::FlatColor flat_of(SPStop* stop) {
    if (stop && stop->style) {
        if (auto var = stop->style->stop_color.cssVarValue()) {
            if (auto name = Css::parse_css_var(var->raw())) {
                if (auto swatch = stop->document ? stop->document->findSwatch(*name) : nullptr) {
                    return *swatch;
                }
            }
        }
        return stop->getColor();
    }
    return {std::monostate{}};
}

// Row key for a paint; see PaintKey.
PaintKey flat_key(const Linea::FlatColor& paint) {
    if (auto swatch = std::get_if<Linea::Swatch>(&paint)) {
        return {swatch->color().toRGBA(), swatch->cssName()};
    }
    if (auto color = std::get_if<Color>(&paint)) {
        return {color->toRGBA(), {}};
    }
    return {};
}

// The resolved color of a paint, for display and ordering.
Color flat_resolved(const Linea::FlatColor& paint) {
    if (auto color = std::get_if<Color>(&paint)) {
        return *color;
    }
    if (auto swatch = std::get_if<Linea::Swatch>(&paint)) {
        return swatch->color();
    }
    return Color::transparent();
}

// Counts distinct color-bearing paints; reports true once `limit` have been
// seen. Flat colors are deduplicated by value, paintservers by object.
class DistinctColorChecker {
public:
    explicit DistinctColorChecker(unsigned limit)
        : _limit(limit) {}

    bool operator () (const SPIPaint& paint) {
        if (paint.isColor()) {
            _colors.insert(paint.getColor().toRGBA());
        } else if (paint.isPaintserver()) {
            _servers.insert(paint.href->getObject());
        } else {
            return false;
        }
        return _colors.size() + _servers.size() >= _limit;
    }

private:
    unsigned _limit;
    std::unordered_set<uint32_t> _colors;
    std::unordered_set<const SPObject*> _servers;
};

// Feed every paint the collector could reach — own paints, descendants, <use>
// clones, mask content, pattern content, marker children — to `check`, ending
// the walk once enough distinct paints are found. Mirrors what collectColors
// walks, without the document-mutating parts (no gradient forking).
bool colors_in(DistinctColorChecker& check, const SPObject* obj) {
    if (!obj || cast<SPImage>(obj)) {
        return false;
    }
    if (auto item = cast<SPItem>(obj)) {
        if (auto use = cast<SPUse>(item)) {
            // The clone's colors live in its shadow child.
            return use->child && colors_in(check, use->child);
        }
        if (SPStyle* style = item->style) {
            // a line has no interior — its fill can be defined but paints
            // nothing (the default black must not count as a color)
            const bool can_fill = !cast<SPLine>(item);
            if ((can_fill && check(style->fill)) || check(style->stroke)) {
                return true;
            }
            if (auto mask = cast<SPMask>(item->getMaskObject())) {
                for (const auto& child : mask->children) {
                    if (colors_in(check, &child)) return true;
                }
            }
            for (auto server : {style->getFillPaintServer(), style->getStrokePaintServer()}) {
                if (auto pattern = cast<SPPattern>(server)) {
                    for (const auto& child : pattern->rootPattern()->children) {
                        if (colors_in(check, &child)) return true;
                    }
                }
            }
            for (const auto& marker :
                 {style->marker_start.getValue(), style->marker_mid.getValue(), style->marker_end.getValue()}) {
                if (marker.size() >= 5 && item->document) {
                    std::string marker_id = marker.substr(4, marker.size() - 5);
                    auto m = item->document->getObjectByHref(marker_id);
                    if (auto marker_obj = cast<SPMarker>(m)) {
                        for (auto child : marker_obj->item_list()) {
                            if (colors_in(check, child)) return true;
                        }
                    }
                }
            }
        }
    }
    for (const auto& child : obj->children) {
        if (colors_in(check, &child)) return true;
    }
    return false;
}

} // namespace

bool selection_supports_recolor(Selection* selection) {
    // the root item pretending to be a front page is not a real selection
    if (!selection || is<SPRoot>(selection->singleItem())) {
        return false;
    }
    // a lone shape is recolored through its own fill/stroke — the panel
    // would only echo those paints back
    if (auto single = selection->singleItem(); is<SPShape>(single)) {
        return false;
    }
    // a lone item is only worth recoloring when it carries more than one
    // color; any single color-bearing object is enough for a multi selection
    DistinctColorChecker check(selection->size() > 1 ? 1 : 2);
    for (auto item : selection->items()) {
        if (colors_in(check, item)) return true;
    }
    return false;
}

/*
 * reset selected object colors to their original colors  all at once
 * used when LP checkbox is unchecked
 */
void ObjectColorSet::revertToOriginalColors(bool is_reset_clicked) {
    for (auto& [key, items] : _selected_colors) {
        if (is_reset_clicked) {
            items.second->new_color = items.second->old_color;
        }
        applyNewColorToSelection(key, items.second->old_color);
    }
}

/*
 * convert selected object colors to the new choosen colors all at once
 * used when LP checkbox is unchecked then checked again
 */
void ObjectColorSet::convertToRecoloredColors() {
    for (const auto& [key, items] : _selected_colors) {
        if (items.second) {
            auto new_paint = items.second->new_color;
            applyNewColorToSelection(key, new_paint);
        }
    }
}

/*
 * loop over selection and lowers opacity for items with color
 * that doesn't match the parameter color for when user hovers on
 * any colorpreview in the list to highlight the hovered on colored objects
 */
void ObjectColorSet::changeOpacity(bool change_opacity, PaintKey hovered_key, bool is_preview) {
    for (const auto& [key, value] : _selected_colors) {
        auto paint = is_preview ? value.second->new_color : value.second->old_color;
        if (change_opacity && !(key == hovered_key)) {
            // dimming writes a literal; restoring writes the paint itself so a
            // swatch use gets its var() reference back
            auto dimmed = flat_resolved(paint);
            dimmed.setOpacity(0.05);
            paint = dimmed;
        }
        applyNewColorToSelection(key, paint);
    }
}

/*
 * get stops vector from the _gradient_stops map and loop over it to
 * set them to the new color
 */
void ObjectColorSet::recolorStops(const PaintKey& key, const Linea::FlatColor& paint) {
    auto stops_vector = _gradient_stops.find(key);
    if (stops_vector == _gradient_stops.end()) {
        return;
    }
    for (auto stop : stops_vector->second) {
        if (auto swatch = std::get_if<Linea::Swatch>(&paint)) {
            stop->setSwatch(*swatch);
        } else if (auto color = std::get_if<Color>(&paint)) {
            stop->setColor(*color);
        }
    }
}

/*
 * loop over stops list and populate the _gradient_stops
 * it has a different type of access than the _selected_colors map
 * so it has a independent map as it stores just a part of the item not the whole item
 * like _selected_colors map
 */
void ObjectColorSet::populateStopsMap(SPStop* stop) {
    while (stop) {
        _gradient_stops[flat_key(flat_of(stop))].push_back(stop);
        stop = stop->getNextStop();
    }
}

/*
 * populate _selected_colors map with the color as a string key with vector of objects that
 * have the same color and a pair of colors that has the old and new colors of type color
 * to ensure easy access on both colors
 *
 */
void ObjectColorSet::populateMap(Linea::FlatColor paint, SPObject* item, ObjectStyleType type,
                                 const std::string& kind) {
    if (std::holds_alternative<std::monostate>(paint)) {
        return;
    }
    if (auto color = std::get_if<Color>(&paint)) {
        color->enableOpacity(true);
    }
    auto key = flat_key(paint);
    ColorRef ref{item, kind, type};
    ColorPair pair{paint, paint};
    auto _selected = _selected_colors.find(key);
    // search if key exist and just push the object to the objects vector
    if (_selected != _selected_colors.end()) {
        _selected->second.first.push_back(ref);
    } else { // create key and push the object and their color ref
        colors.push_back(flat_resolved(paint));
        color_wheel_colors_map[key] = colors.size() - 1;
        _selected_colors.emplace(key, std::make_pair(std::vector<ColorRef>{ref}, pair));
    }
}

void ObjectColorSet::changeObjectColor(const ColorRef& item, const Linea::FlatColor& paint) {
    if (item.kind == "stop") {
        return;
    }
    std::string c;
    if (auto swatch = std::get_if<Linea::Swatch>(&paint)) {
        // swatches apply by reference: fill/stroke becomes var(--name)
        c = swatch->cssVar();
    } else if (auto color = std::get_if<Color>(&paint)) {
        c = color->toString(true);
    } else {
        return;
    }

    SPCSSAttr* css = sp_repr_css_attr_new();
    sp_repr_css_set_property_string(css, item.kind.c_str(), c);
    if (!item.item->getId()) { // for handling text content that inheirts its style from parent
        auto repr = item.item->parent->getRepr();
        sp_repr_css_change(repr, css, "style");
    } else {
        // Write only this element's style — the ColorRef names the owner of
        // the collected paint; a recursive apply would clobber tspan children
        // carrying different colors.
        item.item->changeCSS(css, "style");
    }
    sp_repr_css_attr_unref(css);
}

void ObjectColorSet::clearData() {
    colors.clear();
    _gradient_stops.clear();
    _selected_colors.clear();
    color_wheel_colors_map.clear();
}

bool ObjectColorSet::setSelectedNewColor(const std::vector<Colors::Color>& new_colors) {
    if (new_colors.empty() || new_colors.size() != colors.size()) {
        return false;
    }
    for (auto& [key, value] : _selected_colors) {
        int index = color_wheel_colors_map[key];
        value.second->new_color = new_colors[index];
    }
    return true;
}

std::vector<ColorRef>& ObjectColorSet::getSelectedItems(const PaintKey& key) {
    static std::vector<ColorRef> empty;
    if (auto it = _selected_colors.find(key); it != _selected_colors.end()) {
        return it->second.first;
    }
    return empty;
}

int ObjectColorSet::getColorIndex(const PaintKey& key) const {
    if (auto it = color_wheel_colors_map.find(key); it != color_wheel_colors_map.end()) {
        return it->second;
    }
    return -1;
}

std::optional<Color> ObjectColorSet::getColor(int index) const {
    if (index < 0 || index >= colors.size()) {
        return {};
    }

    return colors[index];
}

bool ObjectColorSet::applyNewColorToSelection(const PaintKey& key, const Linea::FlatColor& new_paint) {
    std::vector<ColorRef>& items = getSelectedItems(key);
    if (items.empty()) {
        return false;
    }

    for (const auto& item : items) {
        changeObjectColor(item, new_paint);
    }
    recolorStops(key, new_paint);
    return true;
}

void ObjectColorSet::setSelectedNewColor(const PaintKey& key, const Linea::FlatColor& new_paint) {
    if (auto it = _selected_colors.find(key); it != _selected_colors.end()) {
        it->second.second->new_color = new_paint;
    }
}

std::optional<Linea::FlatColor> ObjectColorSet::getSelectedNewColor(const PaintKey& key) const {
    auto _selected = _selected_colors.find(key);
    if (_selected != _selected_colors.end()) {
        return _selected->second.second->new_color;
    }
    return {};
}

namespace {

class ColorsExtractor {
public:
    explicit ColorsExtractor(ObjectColorSet& m)
        : manager{m} {}

    void collectColors(std::vector<SPObject*> objects, ObjectStyleType type = ObjectStyleType::None);

private:
    ObjectColorSet& manager;

    void extractGradientStops(SPObject* object, bool isFill);
    void extractMeshStops(std::vector<std::vector<SPMeshNode*>>& mesh_nodes, SPObject* object, ObjectStyleType type);
    void extractObjectColors(SPObject* object, ObjectStyleType type = ObjectStyleType::None);
    void extractObjectStyle(SPObject* object, ObjectStyleType type = ObjectStyleType::None, SPUse* use = nullptr);
    void extractPatternColors(SPPattern* pattern);
    void extractMarkerColors(const Glib::ustring& marker, SPObject* object);
};

/*
 * loops over the vector of objects , firstly try to dynamically cast the spobject to spitem
 * if it is casted check if it is a mask or not if mask extract the spobjects
 * from it push into vector of spobjects then call collectColors recursivley with this vector
 * after this it calls extractObjectColors on the object it self
 */
void ColorsExtractor::collectColors(std::vector<SPObject*> objects, ObjectStyleType type) {
    for (auto object : objects) {
        if (auto item = cast<SPItem>(object)) {
            if (auto mask = cast<SPMask>(item->getMaskObject())) {
                std::vector<SPObject*> children_vec;
                for (auto& child : mask->children) {
                    children_vec.push_back(&child);
                }
                collectColors(children_vec, ObjectStyleType::Mask);
            }
        }
        extractObjectColors(object, type);
    }
}

/*
 * checks if object is an spgroup if it is loop over group's children
 * call extractObjectColors recursivley on group's children
 * if it is not group call extractObjectStyle
 */
void ColorsExtractor::extractObjectColors(SPObject* object, ObjectStyleType type) {
    if (!object) {
        return;
    }
    if (auto group = cast<SPGroup>(object)) {
        for (auto& child : group->children) {
            extractObjectColors(&child, type);
        }
    } else if (auto use = cast<SPUse>(object)) {
        extractObjectStyle(use->child, type, use);
    } else {
        extractObjectStyle(object, type);
        // Text objects keep their colors on tspan children; other child-
        // bearing items (links, switches, flow content) recurse the same way.
        for (auto& child : object->children) {
            extractObjectColors(&child, type);
        }
    }
}

/*
 * firstly extract the objects markers value which has 3 markers per object (optional)
 * check for fill types (flat fill, pattern fill, gradient fill) to populate the _selected_colors map
 * do same for stroke types
 */
void ColorsExtractor::extractObjectStyle(SPObject* object, ObjectStyleType type, SPUse* use) {
    // check object style; images are replaced elements — fill/stroke paint
    // nothing, so collecting them would report colors that recolor nothing
    // (this also rejects <use> clones of images, whose shadow child is an
    // SPImage)
    if (!object || !object->style || cast<SPImage>(object)) {
        return;
    }
    SPStyle* style = object->style;
    extractMarkerColors(style->marker_start.getValue(), object);
    extractMarkerColors(style->marker_mid.getValue(), object);
    extractMarkerColors(style->marker_end.getValue(), object);

    // get flat fills (a var() fill counts as a swatch use); a line has no
    // interior — its fill can be defined but paints nothing, including the
    // default black, so it contributes no row
    const bool can_fill = !cast<SPLine>(object);
    if (can_fill && style->fill.isColor()) {
        ObjectStyleType fill_type = type == ObjectStyleType::None ? ObjectStyleType::Fill : type;
        manager.populateMap(flat_of(style->fill, object->document), use ? use : object, fill_type, "fill");

    } else if (can_fill && style->fill.isPaintserver()) {
        // paint server can be pattern or gradient
        // get gradient stops strokes
        auto ps = style->getFillPaintServer();
        if (auto pattern = cast<SPPattern>(ps)) {
            extractPatternColors(pattern);
        }
        extractGradientStops(object, true);
    }

    if (style->stroke.isColor()) {
        ObjectStyleType stroke_type = type == ObjectStyleType::None ? ObjectStyleType::Stroke : type;
        manager.populateMap(flat_of(style->stroke, object->document), use ? use : object, stroke_type, "stroke");
    } else if (style->stroke.isPaintserver()) {
        // get gradient stops strokes
        auto ps = style->getStrokePaintServer();
        if (auto pattern = cast<SPPattern>(ps)) {
            extractPatternColors(pattern);
        }
        extractGradientStops(object, false);
    }
}

/*
 * check if paint server is spgradient then check if it has patches for extracting mesh gradient
 * if it is mesh get its node array and pass it to extractMeshStops
 * if not mesh we firstly fork the gradient so we unlink its shared stops with other similar gradients
 * so change in selected one doesn't affect the unselected similar one (has same stops colors)
 * then call populateStopsMap to save stops refrencess
 * then call populateMap to save the spgradient object as a whole to have gradients colors in
 * the color list
 */
void ColorsExtractor::extractGradientStops(SPObject* object, bool isFill) {
    auto paint_server = isFill ? object->style->getFillPaintServer() : object->style->getStrokePaintServer();
    if (paint_server && cast<SPGradient>(paint_server)) {
        auto gradient = cast<SPGradient>(paint_server);
        if (!gradient) {
            return;
        }
        if (auto vectorGradient = gradient->getVector()) {
            if (vectorGradient->hasPatches()) {
                vectorGradient->ensureArray();
                std::unique_ptr<SPMeshNodeArray> nodeArray;
                if (auto mesh = cast<SPMeshGradient>(gradient)) {
                    nodeArray = std::make_unique<SPMeshNodeArray>(mesh);
                    extractMeshStops(nodeArray->nodes, object, ObjectStyleType::Mesh);
                }

            } else {
                gradient = sp_gradient_get_forked_vector_if_necessary(gradient, true);
                if (!gradient) {
                    return;
                }
                gradient->ensureVector();
                manager.populateStopsMap(gradient->getFirstStop());
            }
        }
        bool is_swatch = gradient->getVector()->isSwatch();
        ObjectStyleType type;
        if (is_swatch) {
            type = ObjectStyleType::Swatch;
        } else if (is<SPLinearGradient>(gradient)) {
            type = ObjectStyleType::Linear;
        } else if (is<SPRadialGradient>(gradient)) {
            type = ObjectStyleType::Radial;
        }
        for (auto& child : gradient->children) {
            if (auto stop = cast<SPStop>(&child)) {
                manager.populateMap(flat_of(stop), object, type, "stop");
            }
        }
    }
}

/*
 * mesh_nodes is a vector of vector of stops so we loop over it normally
 * call populateStopsMap and populateMap to populate both maps
 */
void ColorsExtractor::extractMeshStops(std::vector<std::vector<SPMeshNode*>>& mesh_nodes, SPObject* item,
                                       ObjectStyleType type) {
    for (const auto& nodes : mesh_nodes) {
        for (const auto& node : nodes) {
            manager.populateStopsMap(node->stop);
            if (node->color.has_value()) {
                manager.populateMap(flat_of(node->stop), item, type, "stop");
            }
        }
    }
}

/*
 * get root pattern then loop over its children and do the whole extraction process by calling
 * extractObjectColors to check for spgroups in pattern children
 */
void ColorsExtractor::extractPatternColors(SPPattern* pattern) {
    auto root = pattern->rootPattern();
    for (auto& child : root->children) {
        extractObjectColors(&child, ObjectStyleType::Pattern);
    }
}

/*
 * extract marker id from marker to get it by herf from the xml tree
 * then try to cast the result to spmarker
 * loop over the spmarker children and do the extraction process on every child
 * by calling extractObjectColors
 */
void ColorsExtractor::extractMarkerColors(const Glib::ustring& marker, SPObject* object) {
    if (marker.size() >= 5 && object->document) {
        std::string marker_id = marker.substr(4, marker.size() - 5);
        auto m = object->document->getObjectByHref(marker_id);
        if (!m) {
            return;
        }
        if (auto marker_obj = cast<SPMarker>(m)) {
            for (auto child : marker_obj->item_list()) {
                extractObjectColors(child, ObjectStyleType::Marker);
            }
        }
    }
}

} // namespace

ObjectColorSet collect_colours(const std::vector<SPObject*>& objects, ObjectStyleType type) {
    ObjectColorSet result;
    ColorsExtractor(result).collectColors(objects, type);
    return result;
}

ObjectColorSet collect_selection_colors(Inkscape::Selection* selection) {
    if (!selection) {
        return {};
    }
    auto items = selection->items();
    auto objects = std::vector<SPObject*>(items.begin(), items.end());
    return collect_colours(objects);
}

/*
 * Build the row list for the recolor UI: one entry per distinct color, in the
 * order the colors were collected. Per-kind counts mirror the original GTK
 * panel: swatch uses are recorded twice per object, so they are halved for
 * display.
 */
void ObjectColorSet::preserveOriginalColors(const ObjectColorSet& prev) {
    for (auto& [key, items] : _selected_colors) {
        if (auto it = prev._selected_colors.find(key); it != prev._selected_colors.end()) {
            items.second->old_color = it->second.second->old_color;
        }
    }
}

std::vector<RecolorEntry> recolor_entries(const ObjectColorSet& set) {
    std::vector<RecolorEntry> entries;
    for (const auto& [key, value] : set.getSelectedColorsMap()) {
        RecolorEntry entry;
        entry.key = key;
        entry.original = value.second->old_color;
        entry.current = value.second->new_color;
        for (const auto& ref : value.first) {
            auto it = std::find_if(entry.kinds.begin(), entry.kinds.end(),
                                   [&](const auto& k) { return k.first == ref.type; });
            if (it == entry.kinds.end()) {
                entry.kinds.emplace_back(ref.type, 1);
            } else {
                ++it->second;
            }
        }
        // Swatch uses are recorded twice per object; halve for display.
        for (auto& [type, count] : entry.kinds) {
            if (type == ObjectStyleType::Swatch) {
                count /= 2;
            }
        }
        for (const auto& [type, count] : entry.kinds) {
            entry.usage_count += count;
        }
        entries.push_back(std::move(entry));
    }
    // Order by similarity rather than discovery: near-achromatic colors
    // first (by lightness — their hue is meaningless), then chromatic
    // colors by hue with lightness as the tiebreak. The original color is
    // the key so the order stays stable while a picker edit is in flight.
    auto similarity_key = [](const Color& c) {
        if (auto hsl = c.converted(Colors::Space::Type::HSL)) {
            double h = (*hsl)[0], s = (*hsl)[1], l = (*hsl)[2];
            if (s < 0.05) {
                return std::tuple(0, l, 0.0);
            }
            return std::tuple(1, h, l);
        }
        return std::tuple(0, 0.5, 0.0);
    };
    std::sort(entries.begin(), entries.end(), [&](const auto& a, const auto& b) {
        return similarity_key(flat_resolved(a.original)) < similarity_key(flat_resolved(b.original));
    });
    return entries;
}

/*
 * Apply a new color to every recorded use of key_color. The undo key embeds
 * the color key, so a continuous drag on one color coalesces into a single
 * undo step while recoloring a different color starts a new one.
 */
void apply_recolor(SPDocument* document, ObjectColorSet& set, const PaintKey& key, const Linea::FlatColor& new_paint,
                   unsigned tag) {
    if (!document) {
        return;
    }
    if (!set.applyNewColorToSelection(key, new_paint)) {
        return;
    }
    set.setSelectedNewColor(key, new_paint);
    char undo_key[80];
    if (key.swatch_name.empty()) {
        snprintf(undo_key, sizeof(undo_key), "recolor-items-%08x", key.color);
    } else {
        snprintf(undo_key, sizeof(undo_key), "recolor-items-%s", key.swatch_name.c_str());
    }
    DocumentUndo::maybeDone(document, undo_key, RC_("Undo", "Recolor items"), "object-recolor-art", tag);
}

void reset_recolors(SPDocument* document, ObjectColorSet& set, unsigned tag) {
    if (!document) {
        return;
    }
    set.revertToOriginalColors(true);
    DocumentUndo::done(document, RC_("Undo", "Reset colors"), "object-recolor-art", tag);
}

} // namespace Inkscape
