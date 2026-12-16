// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * The context in which a single CanvasItem tree exists. Holds the root node and common state.
 */

#ifndef SEEN_CANVAS_ITEM_CONTEXT_H
#define SEEN_CANVAS_ITEM_CONTEXT_H

#include <sigc++/scoped_connection.h>
#include <2geom/affine.h>

#include "util/snapshot-context.h"

namespace Inkscape {

namespace UI::Widget {
class Canvas;
}
namespace Handles {
class Css;
}

class CanvasItem;
class CanvasItemGroup;

class CanvasItemContext final : public Util::SnapshotContext<CanvasItem> {
public:
    CanvasItemContext(UI::Widget::Canvas* canvas);
    CanvasItemContext(const CanvasItemContext&) = delete;
    CanvasItemContext& operator = (const CanvasItemContext&) = delete;
    ~CanvasItemContext();

    // Structure
    UI::Widget::Canvas* canvas() const { return _canvas; }
    CanvasItemGroup* root() const { return _root; }

    // Overlay trees are rendered synchronously each frame; their dirty requests only need a
    // widget repaint rather than a content tile re-render.
    bool is_overlay() const { return _is_overlay; }
    void set_overlay(bool overlay) { _is_overlay = overlay; }

    // Geometry
    const Geom::Affine& affine() const { return _affine; }
    void setAffine(const Geom::Affine& affine) { _affine = affine; }

    bool yaxisdown() const { return _yaxisdown; }
    void setYaxisdown(bool yaxisdown) { _yaxisdown = yaxisdown; }

    // Control handle styling
    const std::shared_ptr<const Handles::Css>& handlesCss() const { return _handles_css; }
    bool handlesDark() const { return _dark_handles; }
    void setHandlesDark(bool dark);

private:
    // Structure
    UI::Widget::Canvas* _canvas;
    CanvasItemGroup* _root;
    bool _is_overlay = false;

    // Geometry
    Geom::Affine _affine;
    bool _yaxisdown = true;

    // Control handle styling
    std::shared_ptr<const Handles::Css> _handles_css;
    bool _dark_handles = false;
    sigc::scoped_connection _css_updated_conn;
    sigc::connection _device_scale_conn;
};

} // namespace Inkscape

#endif // SEEN_CANVAS_ITEM_CONTEXT_H
