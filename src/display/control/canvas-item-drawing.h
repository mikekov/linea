// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * A class to render the SVG drawing.
 */
/*
 * Author:
 *   Tavmjong Bah
 *
 * Copyright (C) 2020 Tavmjong Bah
 *
 * Rewrite of _SPCanvasArena.
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef SEEN_CANVAS_ITEM_DRAWING_H
#define SEEN_CANVAS_ITEM_DRAWING_H

#include <memory>
#include <mutex>
#include <optional>
#include <cairomm/refptr.h>
#include <cairomm/region.h>
#include <cairomm/surface.h>
#include <sigc++/scoped_connection.h>
#include <sigc++/signal.h>

#include "canvas-item.h"
#include "colors/color.h"
#include "preferences.h"

namespace Linea {

class Drawing;
class DrawingItem;
class Updatecontext;

class CanvasItemDrawing final : public CanvasItem {
public:
    CanvasItemDrawing(CanvasItemGroup* group);

    // Selection
    bool contains(const Geom::Point& p, double tolerance = 0) override;

    // Display
    Linea::Drawing* get_drawing() { return _drawing.get(); }

    // Drawing items
    void set_active(Linea::DrawingItem* active);
    Linea::DrawingItem* get_active() { return _active_item ? _active_item->second : nullptr; }

    // Events
    bool handle_event(const CanvasEvent& event) override;
    void set_sticky(bool sticky) { _sticky = sticky; }
    void set_pick_outline(bool pick_outline) { _pick_outline = pick_outline; }

    // Invalidation (dirty rect in drawing coordinates).
    void redraw_drawing_area(const Geom::IntRect& area);

    // Pixel preview
    void set_pixel_preview(bool enabled);
    void set_pixel_preview_cap(double cap);
    bool get_pixel_preview() const { return _pixel_preview; }
    double get_pixel_preview_cap() const { return _pixel_preview_cap; }

    // Signals
    sigc::connection connect_drawing_event(sigc::slot<bool(const CanvasEvent&, Linea::DrawingItem*)> slot) {
        return _drawing_event_signal.connect(slot);
    }

    // Emitted when pixel preview state or resolution cap changes.
    sigc::connection connect_pixel_preview_changed(sigc::slot<void()> slot) {
        return _pixel_preview_changed_signal.connect(std::move(slot));
    }

    void setCursorTolerance(double tol) { _cursor_tolerance = tol; }

    // Whether the canvas background is dark; selects the "ondark" vs "onlight"
    // wireframe color for Outline display mode.
    void setCanvasDark(bool dark);

protected:
    ~CanvasItemDrawing() override;

    void _update(bool propagate) override;
    void _render(Linea::CanvasItemBuffer& buf) const override;

    // Selection
    Geom::Point _c;
    double _delta = Geom::infinity();
    std::optional<std::pair<unsigned, Linea::DrawingItem*>> _active_item;

    // Display
    std::unique_ptr<Linea::Drawing> _drawing;
    Geom::Affine _drawing_affine;

    // Pixel preview: drawing is rendered at a capped resolution and magnified.
    void _ensure_preview_store(const Geom::IntRect& needed) const;
    bool _pixel_preview = false;
    double _pixel_preview_cap = 1.0; // Max resolution in canvas px per document px (1.0 = 100%).
    double _preview_scale = 1.0;     // Canvas -> drawing coordinate scale (<= 1).
    mutable std::mutex _preview_mutex;
    mutable Cairo::RefPtr<Cairo::ImageSurface> _preview_surface;
    mutable Geom::IntRect _preview_rect;
    mutable Cairo::RefPtr<Cairo::Region> _preview_clean;

    // Events
    bool _cursor = false;
    bool _sticky = false; // Pick anything, even if hidden.
    bool _pick_outline = false;

    // Signals
    sigc::signal<bool(const CanvasEvent&, Linea::DrawingItem*)> _drawing_event_signal;
    sigc::signal<void()> _pixel_preview_changed_signal;

    // Prefs
    void _loadPrefs();
    void _apply_outline_color();
    std::unique_ptr<Preferences::PreferencesObserver> _pref_tracker;
    double _cursor_tolerance = 1.0;
    Colors::Color _outline_default = Colors::Color::black();
    std::optional<Colors::Color> _outline_onlight;
    std::optional<Colors::Color> _outline_ondark;
    bool _canvas_dark = false;

private:
    unsigned get_flags() const;

    sigc::scoped_connection _drawing_updated_connection;
    sigc::scoped_connection _redraw_area_connection;
    sigc::scoped_connection _active_item_deleted;
};

} // namespace Linea

#endif // SEEN_CANVAS_ITEM_DRAWING_H
