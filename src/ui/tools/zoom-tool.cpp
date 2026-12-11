// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Handy zooming tool
 *
 * Authors:
 *   Lauris Kaplinski <lauris@kaplinski.com>
 *   Frank Felfe <innerspace@iname.com>
 *   bulia byak <buliabyak@users.sf.net>
 *
 * Copyright (C) 1999-2002 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "zoom-tool.h"

#include "rubberband.h"
#include "selection-chemistry.h"
#include "ui/widget/events/canvas-event.h"

namespace Inkscape::UI::Tools {

ZoomTool::ZoomTool(SPDesktop* desktop)
    : ToolBase(desktop, "/tools/zoom", "zoom-in.svg")
    , mod_canvas_zoom_invert(Modifiers::Modifier::get(Modifiers::Type::CANVAS_ZOOM_INVERT)) {
    auto prefs = Preferences::get();

    if (prefs->getBool("/tools/zoom/selcue")) {
        enableSelectionCue();
    }

    if (prefs->getBool("/tools/zoom/gradientdrag")) {
        enableGrDrag();
    }
}

ZoomTool::~ZoomTool() {
    enableGrDrag(false);
    ungrabCanvasEvents();
}

bool ZoomTool::root_handler(const CanvasEvent& event) {
    auto prefs = Preferences::get();
    tolerance = prefs->getIntLimited("/options/dragtolerance/value", 0, 0, 100);
    const double zoom_inc = prefs->getDoubleLimited("/options/zoomincrement/value", M_SQRT2, 1.01, 10);

    bool ret = false;

    inspect_event(
        event,
        [&](const ButtonPressEvent& event) {
            if (event.num_press != 1) {
                return;
            }

            const auto button_w = event.pos;
            const auto button_dt = _desktop->w2d(button_w);

            if (event.button == 1) {
                saveDragOrigin(event.pos);
                auto rubberband = Rubberband::get(_desktop);
                rubberband->start(_desktop, button_dt);
                escaped = false;
                ret = true;
            } else if (event.button == 3) {
                const auto invert = mod_canvas_zoom_invert->active(event.modifiers);
                const double zoom_rel = invert ? zoom_inc : 1 / zoom_inc;
                _desktop->zoom_relative(button_dt, zoom_rel);
                ret = true;
            }

            grabCanvasEvents(EventType::KEY_PRESS | EventType::KEY_RELEASE | EventType::BUTTON_PRESS |
                             EventType::BUTTON_RELEASE | EventType::MOTION);
        },

        [&](const MotionEvent& event) {
            if (!(event.modifiers & INK_BUTTON1_MASK)) {
                return;
            }

            if (!checkDragMoved(event.pos)) {
                return;
            }

            const auto motion_dt = _desktop->w2d(event.pos);
            Rubberband::get(_desktop)->move(motion_dt);
            gobble_motion_events(INK_BUTTON1_MASK);

            ret = true;
        },

        [&](const ButtonReleaseEvent& event) {
            const auto button_dt = _desktop->w2d(event.pos);

            if (event.button == 1) {
                const auto b = Rubberband::get(_desktop)->getRectangle();
                const auto invert = mod_canvas_zoom_invert->active(event.modifiers);

                if (b && !within_tolerance && !invert) {
                    _desktop->set_display_area(*b, 10);
                } else if (!escaped) {
                    const double zoom_rel = invert ? 1 / zoom_inc : zoom_inc;
                    _desktop->zoom_relative(button_dt, zoom_rel);
                }

                ret = true;
            }

            Rubberband::get(_desktop)->stop();

            ungrabCanvasEvents();

            xyp = {};
            escaped = false;
        },

        [&](const KeyPressEvent& event) {
            switch (get_latin_keyval(event)) {
                case INK_KEY_Escape:
                    xyp = {};
                    escaped = true;
                    if (!Rubberband::get(_desktop)->isStarted()) {
                        // DANGER: this operation may switch tool and delete *this instance from under us!
                        SelectionHelper::selectNone(_desktop);
                    } else {
                        Rubberband::get(_desktop)->stop();
                    }
                    ret = true;
                    break;

                case INK_KEY_Up:
                case INK_KEY_Down:
                case INK_KEY_KP_Up:
                case INK_KEY_KP_Down:
                    // prevent the zoom field from activation
                    if (!mod_ctrl_only(event)) {
                        ret = true;
                    }
                    break;

                case INK_KEY_Shift_L:
                case INK_KEY_Shift_R:
                    set_cursor("zoom-out.svg");
                    break;

                case INK_KEY_Delete:
                case INK_KEY_KP_Delete:
                case INK_KEY_BackSpace:
                    ret = deleteSelectedDrag(mod_ctrl_only(event));
                    break;

                default:
                    break;
            }
        },

        [&](const KeyReleaseEvent& event) {
            switch (get_latin_keyval(event)) {
                case INK_KEY_Shift_L:
                case INK_KEY_Shift_R:
                    set_cursor("zoom-in.svg");
                    break;
                default:
                    break;
            }
        },

        [&](const CanvasEvent& event) {});

    return ret || ToolBase::root_handler(event);
}

} // namespace Inkscape::UI::Tools
