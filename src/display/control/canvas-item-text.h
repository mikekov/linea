// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef SEEN_CANVAS_ITEM_TEXT_H
#define SEEN_CANVAS_ITEM_TEXT_H

/**
 * A class to represent on-screen text.
 */

/*
 * Author:
 *   Tavmjong Bah
 *
 * Copyright (C) 2020 Tavmjong Bah
 *
 * Rewrite of SPCanvasText.
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include <glibmm/ustring.h>
#include <pangomm/layout.h>
#include <pangomm/rectangle.h>
#include <2geom/point.h>
#include <2geom/transforms.h>

#include "canvas-item.h"

namespace Inkscape {

class CanvasItemText final : public CanvasItem {
public:
    CanvasItemText(CanvasItemGroup* group);
    CanvasItemText(CanvasItemGroup* group, const Geom::Point& p, Glib::ustring text, bool scaled = false);

    // Geometry

    void set_coord(const Geom::Point& p);
    void set_bg_radius(double rad);

    // Selection

    bool contains(const Geom::Point& p, double tolerance = 0) override;

    // Properties

    void set_text(Glib::ustring text);
    void set_fontsize(double fontsize);
    void set_border(double border);
    void set_background(uint32_t background);
    void set_anchor(const Geom::Point& anchor_pt);
    void set_adjust(const Geom::Point& adjust_pt);

    /**
     * Measure the rendered size of a text with the given parameters.
     * Pure function: does not depend on this item's (possibly deferred) state.
     */
    static Geom::Rect measure_text(const Glib::ustring& text, double fontsize, double border,
                                   const std::string& fontname = "sans-serif");

protected:
    ~CanvasItemText() override = default;

    void _update(bool propagate) override;
    void _render(Inkscape::CanvasItemBuffer& buf) const override;

    Geom::Point _p; // Position of text (not box around text).
    Glib::RefPtr<Pango::Layout> _layout;
    Pango::Rectangle _text_extents;
    Geom::Point _anchor_position;
    Geom::Point _adjust_offset;
    Geom::Rect _text_box;
    Glib::ustring _text;
    std::string _fontname = "sans-serif";
    double _fontsize = 10;
    double _border = 3;
    double _bg_rad = 0;
    uint32_t _background = 0x0000007f;
    bool _use_background = true;
    bool _scaled = false;

    Geom::Rect draw_text_and_return_extents();
    static Glib::RefPtr<Pango::Layout> create_layout(const Glib::ustring& text, double fontsize,
                                                     const std::string& fontname);
};

} // namespace Inkscape

#endif // SEEN_CANVAS_ITEM_TEXT_H
