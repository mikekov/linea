// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef SEEN_CANVAS_ITEM_CTRL_H
#define SEEN_CANVAS_ITEM_CTRL_H

/**
 * A class to represent a control node.
 */

/*
 * Authors:
 *   Tavmjong Bah
 *   Sanidhya Singh
 *
 * Copyright (C) 2020 Tavmjong Bah
 *
 * Rewrite of SPCtrl
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include <memory>
#include <2geom/point.h>

#include "canvas-item-enums.h"
#include "canvas-item.h"
#include "ctrl-handle-styling.h"
#include "display/initlock.h"
#include "enums.h" // SP_ANCHOR_X

namespace Inkscape {

// Handle sizes relative to the preferred size
enum class HandleSize { XTINY = -4, TINY = -2, SMALL = -1, NORMAL = 0, LARGE = 1 };

class CanvasItemCtrl : public CanvasItem {
public:
    CanvasItemCtrl(CanvasItemGroup* group);
    CanvasItemCtrl(CanvasItemGroup* group, CanvasItemCtrlType type);
    CanvasItemCtrl(CanvasItemGroup* group, CanvasItemCtrlType type, const Geom::Point& p);

    // Geometry
    void set_position(const Geom::Point& position);

    double closest_distance_to(const Geom::Point& p) const;

    // Selection
    bool contains(const Geom::Point& p, double tolerance = 0) override;

    // Properties
    void set_size(HandleSize rel_size);
    void set_fill(uint32_t rgba) override;
    void set_stroke(uint32_t rgba) override;
    void set_shape(CanvasItemCtrlShape shape);
    void set_size_via_index(int size_index);
    void set_size_default(); // Use preference and type to set size.
    void set_anchor(SPAnchorType anchor);
    void set_angle(double angle);
    void set_type(CanvasItemCtrlType type);
    void set_selected(bool selected = true);
    void set_click(bool click = true);
    void set_hover(bool hover = true);
    void set_normal(bool selected = false);
    void set_preferred_size_parity(int value);

    // do not call directly; only used for invisible handle
    void _set_size(float size);

protected:
    ~CanvasItemCtrl() override = default;

    void _update(bool propagate) override;
    void _render(CanvasItemBuffer& buf) const override;
    void _invalidate_ctrl_handles() override;

    void build_cache(double device_scale) const;
    float get_width() const;
    float get_total_width() const;

private:
    // Geometry
    Geom::Point _position;
    // Display
    InitLock _built;
    mutable std::shared_ptr<const Cairo::ImageSurface> _cache;
    // Properties
    Handles::TypeState _handle;
    CanvasItemCtrlShape _shape = CANVAS_ITEM_CTRL_SHAPE_SQUARE;
    uint32_t _fill = 0x000000ff;
    uint32_t _stroke = 0xffffffff;
    bool _shape_set = false;
    bool _fill_set = false;
    bool _stroke_set = false;
    bool _size_set = false;
    double _angle = 0; // Used for triangles, could be used for arrows.
    SPAnchorType _anchor = SP_ANCHOR_CENTER;
    float _width = 5.0f;
    HandleSize _rel_size = HandleSize::NORMAL;
    Geom::Point _pos;
    // preferred size parity in logical pixels -1 disabled, 0-even, 1-odd >1 minimum size and parity
    int _size_parity = -1;

    // Resolved style for this control, honoring the canvas's dark/light mode.
    const Handles::Style& handle_style() const;
    // get effective stroke width
    float get_stroke_width() const;
    // for debugging only - save handles to "handle.png"
    void _dump();
};

} // namespace Inkscape

#endif // SEEN_CANVAS_ITEM_CTRL_H
