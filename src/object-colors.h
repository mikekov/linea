// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * This file is for the logic behind the RecolorArt widget.
 */
/*
 * Authors:
 *   Fatma Omara <ftomara647@gmail.com>
 *
 * Copyright (C) 2025 authors
 */

#ifndef INKSCAPE_OBJECT_COLORS_H
#define INKSCAPE_OBJECT_COLORS_H

#include <unordered_map>

#include "colors/color.h"
#include "flat-color.h"

class SPObject;
class SPStop;
class SPDocument;

namespace Inkscape {

enum class ObjectStyleType {
    None,
    Fill,
    Stroke,
    Pattern,
    Swatch,
    Linear,
    Radial,
    Mesh,
    Mask,
    Marker,
};

struct ColorRef {
    SPObject* item;
    std::string kind;
    ObjectStyleType type;
};

// Baseline and replacement paint for one row. A Swatch is a var() reference to
// a document custom property; anything else is a literal color.
struct ColorPair {
    Linea::FlatColor old_color;
    Linea::FlatColor new_color;
};

// Row key for a distinct paint: a flat color keys by its RGBA value; a swatch
// use keys by the swatch's custom property name — so a swatch always forms its
// own row, never merging with a same-valued flat color.
struct PaintKey {
    uint32_t color = 0;      ///< resolved color RGBA
    std::string swatch_name; ///< custom property name for swatch uses; empty for flat colors
    bool operator == (const PaintKey&) const = default;
};

struct PaintKeyHash {
    std::size_t operator () (const PaintKey& key) const {
        return std::hash<uint32_t>{}(key.color) ^ (std::hash<std::string>{}(key.swatch_name) << 1);
    }
};

class ObjectColorSet {
public:
    using SelectedColorsMap =
        std::unordered_map<PaintKey, std::pair<std::vector<ColorRef>, std::optional<ColorPair>>, PaintKeyHash>;

    void populateMap(Linea::FlatColor paint, SPObject* style, ObjectStyleType type, const std::string& kind);
    void revertToOriginalColors(bool is_reset_clicked = false);
    void convertToRecoloredColors();
    void populateStopsMap(SPStop* stop);
    void recolorStops(const PaintKey& key, const Linea::FlatColor& paint);
    void changeObjectColor(const ColorRef& item, const Linea::FlatColor& paint);
    void changeOpacity(bool change_opacity = false, PaintKey hovered_key = {}, bool is_preview = true);
    void setSelectedNewColor(const PaintKey& key, const Linea::FlatColor& new_paint);
    std::optional<Linea::FlatColor> getSelectedNewColor(const PaintKey& key) const;
    bool isGradientStopsEmpty() const { return _gradient_stops.empty(); }
    bool isColorsEmpty() const { return colors.empty(); }
    void clearData();
    bool setSelectedNewColor(const std::vector<Colors::Color>& new_colors);
    PaintKey getFirstKey() const { return _selected_colors.begin()->first; }
    std::vector<ColorRef>& getSelectedItems(const PaintKey& key);
    int getColorIndex(const PaintKey& key) const;
    std::vector<Colors::Color>& getColors() { return colors; }
    std::optional<Colors::Color> getColor(int index) const;
    const SelectedColorsMap& getSelectedColorsMap() const { return _selected_colors; }
    bool applyNewColorToSelection(const PaintKey& key, const Linea::FlatColor& new_paint);
    /// Preserve this set's baseline (original) colors for keys also present in
    /// `prev`. Recollecting after the document was already recolored reads the
    /// new colors as both old and new; restoring the previous baseline keeps
    /// revert-to-original working and shows the true original in the UI.
    void preserveOriginalColors(const ObjectColorSet& prev);

private:
    SelectedColorsMap _selected_colors;
    std::unordered_map<PaintKey, std::vector<SPStop*>, PaintKeyHash> _gradient_stops;
    std::vector<Colors::Color> colors;
    std::unordered_map<PaintKey, int, PaintKeyHash> color_wheel_colors_map;
};

/// Extract the colors from a list of objects.
ObjectColorSet collect_colours(const std::vector<SPObject*>& objects, ObjectStyleType type = ObjectStyleType::None);

class Selection;

/// One distinct paint found in a selection and where it is used; a row in the
/// recolor UI. `original` is a Swatch when the color reached the document as a
/// var() reference; `current` is the replacement paint (equal to `original`
/// until recolored).
struct RecolorEntry {
    PaintKey key;                                             ///< identifies the paint's uses
    Linea::FlatColor original = Colors::Color::transparent(); ///< paint found in the document
    Linea::FlatColor current = Colors::Color::transparent();  ///< replacement paint
    int usage_count = 0;                                      ///< number of recorded uses
    std::vector<std::pair<ObjectStyleType, int>> kinds;       ///< per-kind usage counts
};

/// Whether the selection supports recoloring: multiple items, or a single
/// item that actually contains more than one color (its own fill/stroke,
/// descendants — including a use's cloned content — mask, or pattern
/// paint server). Does not collect colors.
bool selection_supports_recolor(Inkscape::Selection* selection);

/// Collect the distinct colors used by a selection's items.
ObjectColorSet collect_selection_colors(Inkscape::Selection* selection);

/// List the distinct colors of a set in stable (insertion) order.
std::vector<RecolorEntry> recolor_entries(const ObjectColorSet& set);

/// Replace every recorded use of `key` with `new_paint` (a Swatch writes a
/// var() reference); the change takes effect immediately and is recorded as an
/// undo step tagged with `tag` (SP_OBJECT_USER_MODIFIED_TAG_n of the calling
/// panel, 0 = external).
void apply_recolor(SPDocument* document, ObjectColorSet& set, const PaintKey& key, const Linea::FlatColor& new_paint,
                   unsigned tag = 0);

/// Restore all recorded colors to their originals and record an undo step.
void reset_recolors(SPDocument* document, ObjectColorSet& set, unsigned tag = 0);

} // namespace Inkscape

#endif // INKSCAPE_OBJECT_COLORS_H
