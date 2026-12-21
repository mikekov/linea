// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * @brief SVG feDropShadow filter effect
 *//*
 * Authors:
 *   Ryan Malloy <ryan@supported.systems>
 *
 * Copyright (C) 2025 Ryan Malloy
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef SP_FEDROPSHADOW_H_SEEN
#define SP_FEDROPSHADOW_H_SEEN

#include <optional>

#include "colors/color.h"
#include "number-opt-number.h"
#include "sp-filter-primitive.h"

class SPFeDropShadow final : public SPFilterPrimitive {
public:
    int tag() const override { return tag_of<decltype(*this)>; }

    Geom::Rect calculate_region(const Geom::Rect& region) const override;

    // Getters for testing
    double get_dx() const { return dx; }
    double get_dy() const { return dy; }
    double get_stdDeviation() const { return stdDeviation.getNumber(); }
    double get_flood_opacity() const { return flood_opacity; }
    std::optional<Inkscape::Colors::Color> get_flood_color() const { return flood_color; }

private:
    double dx = 2.0;                                    // Default horizontal offset
    double dy = 2.0;                                    // Default vertical offset
    NumberOptNumber stdDeviation = NumberOptNumber(2.0); // Default blur amount
    std::optional<Inkscape::Colors::Color> flood_color; // Shadow color
    double flood_opacity = 1.0;                         // Default full opacity

    void build(SPDocument* doc, Inkscape::XML::Node* repr) override;
    void set(SPAttr key, const char* value) override;

    std::unique_ptr<Inkscape::Filters::FilterPrimitive> build_renderer(Inkscape::DrawingItem* item) const override;
};

#endif // SP_FEDROPSHADOW_H_SEEN
