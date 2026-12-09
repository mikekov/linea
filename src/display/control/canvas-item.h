// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef SEEN_CANVAS_ITEM_H
#define SEEN_CANVAS_ITEM_H

/**
 * Abstract base class for on-canvas control items.
 */

/*
 * Author:
 *   Tavmjong Bah
 *
 * Copyright (C) 2020 Tavmjong Bah
 *
 * Rewrite of SPCanvasItem
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 *
 * A note about coordinates:
 *
 *   1. Canvas items are constructed using document (SVG) coordinates.
 *   2. Calculations are made in canvas units, which is equivalent of SVG units multiplied by zoom factor.
 *      This is true for bounds and closest distance calculations.
 *   3  Drawing is done in screen units which is the same as canvas units but translated.
 *   The document and canvas origins overlap.
 *   The affine contains only scaling and rotating components.
 */

#include <QCursor>
#include <cstdint>
#include <boost/intrusive/list.hpp>
#include <sigc++/sigc++.h>
#include <2geom/rect.h>

// #include <gdkmm/cursor.h>

#include "canvas-item-buffer.h"
#include "canvas-item-context.h"
#include "canvas-item-enums.h"
#include "ui/widget/events/enums.h"

class SPItem;

namespace Inkscape {

inline constexpr uint32_t CANVAS_ITEM_COLORS[] = {0x0000ff7f, 0xff00007f, 0xffff007f};

namespace UI::Widget {
class Canvas;
}
namespace Util {
template <typename>
class SnapshotContext;
}
class CanvasItemGroup;
struct CanvasEvent;

class CanvasItem {
public:
    CanvasItem(CanvasItemContext* context);
    CanvasItem(CanvasItemGroup* parent);
    CanvasItem(const CanvasItem&) = delete;
    CanvasItem& operator = (const CanvasItem&) = delete;
    void unlink();

    // Structure
    UI::Widget::Canvas* get_canvas() const { return _context->canvas(); }
    CanvasItemGroup* get_parent() const { return _parent; }
    bool is_descendant_of(const CanvasItem* ancestor) const;

    // Z Position
    void set_z_position(int zpos);
    void raise_to_top();    // Move to top of group (last entry).
    void lower_to_bottom(); // Move to bottom of group (first entry).

    // Geometry
    void request_update();
    void update(bool propagate);
    virtual void visit_page_rects(const std::function<void(const Geom::Rect&)>&) const {}
    const Geom::OptRect& get_bounds() const { return _bounds; }

    // Selection
    virtual bool contains(const Geom::Point& p, double tolerance = 0) {
        return _bounds && _bounds->interiorContains(p);
    }
    void grab(EventMask event_mask, const QCursor& = {});
    void ungrab();

    // Display
    void render(Inkscape::CanvasItemBuffer& buf) const;
    bool is_visible() const { return _visible; }
    virtual void set_visible(bool visible);
    void request_redraw(); // queue redraw request

    // Properties
    virtual void set_fill(uint32_t rgba);
    void set_fill(CanvasItemColor color) { set_fill(CANVAS_ITEM_COLORS[color]); }
    void set_fill_pattern(Cairo::RefPtr<Cairo::Pattern> pattern);
    virtual void set_stroke(uint32_t rgba);
    void set_stroke(CanvasItemColor color) { set_stroke(CANVAS_ITEM_COLORS[color]); }
    void set_stroke_width(double width);
    void set_outline(uint32_t color);
    void set_outline_width(double width);
    double get_effective_outline() const;
    void set_name(std::string&& name) { _name = std::move(name); }
    const std::string& get_name() const { return _name; }
    void update_canvas_item_ctrl_sizes(int size_index);

    // Events
    void set_pickable(bool pickable) { _pickable = pickable; }
    bool is_pickable() const { return _pickable; }
    sigc::connection connect_event(const sigc::slot<bool(const CanvasEvent&)>& slot) {
        return _event_signal.connect(slot);
    }
    virtual bool handle_event(const CanvasEvent& event) {
        return _event_signal.emit(event); // Default just emits event.
    }

    // Recursively print CanvasItem tree.
    void canvas_item_print_tree(int level = 0, int zorder = 0) const;

    // Boost linked list member hook, speeds deletion.
    boost::intrusive::list_member_hook<> member_hook;

    static double align_to_pixels05(double, int line_width, int scale_factor);
    static Geom::Point align_to_pixels05(Geom::Point, int line_width, int scale_factor);

protected:
    friend class CanvasItemGroup;
    friend class CanvasItemContext; // access to _invalidate_ctrl_handles
    template <typename>
    friend class Util::SnapshotContext;

    virtual ~CanvasItem();

    // Structure
    CanvasItemContext* _context;
    CanvasItemGroup* _parent;

    // Geometry
    Geom::OptRect _bounds;
    bool _need_update = false;
    const Geom::Affine& affine() const { return _context->affine(); }
    virtual void _update(bool propagate) = 0;
    virtual void _mark_net_invisible();
    virtual void _invalidate_ctrl_handles() {}

    // Display
    bool _visible = true;
    // False until the item's first update() paints it: a fresh item is not
    // net-visible yet, so its first computed bounds trigger request_redraw()
    // via the "reappearing" path.
    bool _net_visible = false;
    virtual void _render(Inkscape::CanvasItemBuffer& buf) const = 0;

    // Selection
    bool _pickable = false; // Most items are just for display and are not pickable!

    // Properties
    uint32_t _fill = CANVAS_ITEM_COLORS[CANVAS_ITEM_SECONDARY];
    Cairo::RefPtr<Cairo::Pattern> _fill_pattern;
    uint32_t _stroke = CANVAS_ITEM_COLORS[CANVAS_ITEM_PRIMARY];
    double _stroke_width = 1.0;
    uint32_t _outline = 0x0;
    double _outline_width = 0;
    std::string _name; // For debugging

    // Events
    sigc::signal<bool(const CanvasEvent&)> _event_signal;

    // Snapshotting
    template <typename F>
    void defer(F&& f) {
        _context->defer(std::forward<F>(f));
    }
};

} // namespace Inkscape

#endif // SEEN_CANVAS_ITEM_H
