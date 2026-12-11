// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * SPKnot implementation
 *
 * Authors:
 *   Lauris Kaplinski <lauris@kaplinski.com>
 *   bulia byak <buliabyak@users.sf.net>
 *   Abhishek Sharma
 *
 * Copyright (C) 1999-2005 authors
 * Copyright (C) 2001-2002 Ximian, Inc.
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "knot.h"

#include <glibmm/i18n.h>

#include "desktop.h"
#include "document-undo.h"
#include "knot-ptr.h"
#include "message-context.h"
#include "ui/tools/node-tool.h"
#include "ui/tools/tool-base.h"
#include "ui/widget/canvas.h" // autoscroll
#include "ui/widget/events/canvas-event.h"

using Inkscape::DocumentUndo;
using Inkscape::EventType;

static constexpr auto KNOT_EVENT_MASK = EventType::BUTTON_PRESS | EventType::BUTTON_RELEASE | EventType::MOTION |
                                        EventType::KEY_PRESS | EventType::KEY_RELEASE;

static const auto nograbenv = getenv("INKSCAPE_NO_GRAB");
static const auto nograb = nograbenv && *nograbenv && *nograbenv != '0';

void SPKnot::unref(SPKnot* knot) {
    if (--knot->ref_count < 1) {
        delete knot;
    }
}

SPKnot::SPKnot(SPDesktop* desktop, const char* tip, Inkscape::CanvasItemCtrlType type, const Glib::ustring& name)
    : desktop(desktop) {
    if (tip) {
        _tip = tip;
    }

    image[SP_KNOT_STATE_NORMAL] = nullptr;
    image[SP_KNOT_STATE_MOUSEOVER] = nullptr;
    image[SP_KNOT_STATE_DRAGGING] = nullptr;
    image[SP_KNOT_STATE_SELECTED] = nullptr;

    ctrl = make_canvasitem<Inkscape::CanvasItemCtrl>(desktop->getCanvasControls(), type); // Shape, mode set
    ctrl->set_name("CanvasItemCtrl:Knot:" + name);

    _event_connection = ctrl->connect_event(sigc::mem_fun(*this, &SPKnot::eventHandler));

    knot_created_callback(this);
}

SPKnot::~SPKnot() {
    // Make sure the knot is not grabbed, as it's destructing can be deferred causing
    // issues like https://gitlab.com/inkscape/inkscape/-/issues/4239
    ctrl->ungrab();
    ctrl.reset();

    // FIXME: cannot snap to destroyed knot (lp:1309050)
    // this->desktop->getTool()->discard_delayed_snap_event();
    knot_deleted_callback(this);
}

void SPKnot::startDragging(const Geom::Point& p, const Geom::IntPoint& xy, uint32_t etime) {
    // save drag origin
    xyp = xy;
    within_tolerance = true;

    this->grabbed_rel_pos = p - this->pos;
    this->drag_origin = this->pos;

    if (!nograb && ctrl) {
        ctrl->grab(KNOT_EVENT_MASK, _cursors[SP_KNOT_STATE_DRAGGING].value_or(QCursor()));
    }
    this->setFlag(SP_KNOT_GRABBED, true);

    grabbed = true;
}

void SPKnot::selectKnot(bool select) {
    setFlag(SP_KNOT_SELECTED, select);
}

bool SPKnot::eventHandler(const Inkscape::CanvasEvent& event) {
    // Run client universal event handler, if present.
    if (event_signal.emit(this, event)) {
        return true;
    }

    bool key_press_event_unconsumed = false;

    SPKnot::ref(this);

    auto prefs = Inkscape::Preferences::get();
    tolerance = prefs->getIntLimited("/options/dragtolerance/value", 0, 0, 100);

    bool consumed = false;

    inspect_event(
        event,
        [&](const Inkscape::ButtonPressEvent& event) {
            if (event.button != 1) {
                return;
            }
            if (event.num_press == 2) {
                doubleclicked_signal.emit(this, event.modifiers);
                grabbed = false;
                moved = false;
                consumed = true;
            } else if (event.num_press == 1 && desktop && desktop->getTool() &&
                       !desktop->getTool()->is_space_panning()) {
                const auto p = desktop->w2d(event.pos);
                startDragging(p, event.pos.floor(), event.time);
                mousedown_signal.emit(this, event.modifiers);
                consumed = true;
            }
        },

        [&](const Inkscape::ButtonReleaseEvent& event) {
            if (event.button == 1 && desktop && desktop->getTool() && !desktop->getTool()->is_space_panning()) {
                // If we have any pending snap event, then invoke it now
                desktop->getTool()->process_delayed_snap_event();
                pressure = 0;

                if (transform_escaped) {
                    transform_escaped = false;
                    consumed = true;
                } else {
                    setFlag(SP_KNOT_GRABBED, false);

                    if (!nograb && ctrl) {
                        ctrl->ungrab();
                    }

                    if (moved) {
                        setFlag(SP_KNOT_DRAGGING, false);
                        ungrabbed_signal.emit(this, event.modifiers);
                    } else {
                        click_signal.emit(this, event.modifiers);
                    }

                    grabbed = false;
                    moved = false;
                    consumed = true;
                }
            }
            Inkscape::UI::Tools::sp_update_helperpath(desktop);
        },

        [&](const Inkscape::MotionEvent& event) {
            if (!(event.modifiers & INK_BUTTON1_MASK) && flags & SP_KNOT_DRAGGING) {
                pressure = 0;

                if (transform_escaped) {
                    transform_escaped = false;
                    consumed = true;
                } else {
                    setFlag(SP_KNOT_GRABBED, false);

                    if (!nograb && ctrl) {
                        ctrl->ungrab();
                    }

                    if (moved) {
                        setFlag(SP_KNOT_DRAGGING, false);
                        ungrabbed_signal.emit(this, event.modifiers);
                    } else {
                        click_signal.emit(this, event.modifiers);
                    }

                    grabbed = false;
                    moved = false;
                    consumed = true;
                    Inkscape::UI::Tools::sp_update_helperpath(desktop);
                }
            } else if (grabbed && desktop && desktop->getTool() && !desktop->getTool()->is_space_panning()) {
                consumed = true;

                if (within_tolerance && Geom::LInfty(event.pos.floor() - xyp) < tolerance) {
                    return; // do not drag if we're within tolerance from origin
                }

                // Once the user has moved farther than tolerance from the original location
                // (indicating they intend to move the object, not click), then always process the
                // motion notify coordinates as given (no snapping back to origin)
                within_tolerance = false;

                if (event.extinput.pressure) {
                    pressure = std::clamp(*event.extinput.pressure, 0.0, 1.0);
                } else {
                    pressure = 0.5;
                }

                if (!moved) {
                    setFlag(SP_KNOT_DRAGGING, true);
                    grabbed_signal.emit(this, event.modifiers);
                }

                desktop->getTool()->snap_delay_handler(nullptr, this, event,
                                                       Inkscape::UI::Tools::DelayedSnapEvent::KNOT_HANDLER);
                handler_request_position(event);
                moved = true;
            }
        },

        [&](const Inkscape::EnterEvent& event) {
            setFlag(SP_KNOT_MOUSEOVER, true);
            setFlag(SP_KNOT_GRABBED, false);

            if (!_tip.empty() && desktop && desktop->getTool()) {
                desktop->getTool()->defaultMessageContext()->set(Inkscape::NORMAL_MESSAGE, _tip.c_str());
            }
            desktop->getTool()->use_cursor(_cursors[SP_KNOT_STATE_MOUSEOVER]);

            grabbed = false;
            moved = false;
            consumed = true;
        },

        [&](const Inkscape::LeaveEvent& event) {
            setFlag(SP_KNOT_MOUSEOVER, false);
            setFlag(SP_KNOT_GRABBED, false);

            if (!_tip.empty() && desktop && desktop->getTool()) {
                desktop->getTool()->defaultMessageContext()->clear();
            }
            desktop->getTool()->use_cursor(_cursors[SP_KNOT_STATE_NORMAL]);

            grabbed = false;
            moved = false;
            consumed = true;
        },

        [&](const Inkscape::KeyPressEvent& event) {
            // keybindings for knot
            switch (Inkscape::UI::Tools::get_latin_keyval(event)) {
                case INK_KEY_Escape:
                    setFlag(SP_KNOT_GRABBED, false);

                    if (!nograb && ctrl) {
                        ctrl->ungrab();
                    }

                    if (moved) {
                        setFlag(SP_KNOT_DRAGGING, false);

                        ungrabbed_signal.emit(this, event.modifiers);

                        DocumentUndo::undo(desktop->getDocument());
                        desktop->messageStack()->flash(Inkscape::NORMAL_MESSAGE, _("Node or handle drag canceled."));
                        transform_escaped = true;
                        consumed = true;
                    }

                    grabbed = false;
                    moved = false;

                    desktop->getTool()->discard_delayed_snap_event();
                    break;
                default:
                    consumed = false;
                    key_press_event_unconsumed = true;
                    break;
            }
        },

        [&](const Inkscape::CanvasEvent& event) {});

    SPKnot::unref(this);

    if (key_press_event_unconsumed) {
        return false; // e.g. in case "%" was pressed to toggle snapping, or Q for quick zoom (while dragging a handle)
    } else {
        return consumed || grabbed;
    }
}

void SPKnot::handler_request_position(const Inkscape::MotionEvent& event) {
    const auto motion_w = event.pos;
    const auto motion_dt = desktop->w2d(motion_w);
    auto p = motion_dt - grabbed_rel_pos;

    requestPosition(p, event.modifiers);
    desktop->getCanvas()->enable_autoscroll();
    desktop->set_coordinate_status(pos); // display the coordinate of knot, not cursor - they may be different!

    if (event.modifiers & INK_BUTTON1_MASK) {
        Inkscape::UI::Tools::gobble_motion_events(INK_BUTTON1_MASK);
    }
}

void SPKnot::show() {
    setFlag(SP_KNOT_VISIBLE, true);
}

void SPKnot::hide() {
    setFlag(SP_KNOT_VISIBLE, false);
}

void SPKnot::requestPosition(const Geom::Point& p, unsigned state) {
    bool done = request_signal.emit(this, &const_cast<Geom::Point&>(p), state);

    // If user did not complete, we simply move knot to new position.
    if (!done) {
        setPosition(p, state);
    }
}

void SPKnot::setPosition(const Geom::Point& p, unsigned state) {
    pos = p;

    if (ctrl) {
        ctrl->set_position(p);
    }

    moved_signal.emit(this, p, state);
}

void SPKnot::moveto(const Geom::Point& p) {
    pos = p;

    if (ctrl) {
        ctrl->set_position(p);
    }
}

void SPKnot::setFlag(guint flag, bool set) {
    if (set) {
        this->flags |= flag;
    } else {
        this->flags &= ~flag;
    }

    switch (flag) {
        case SP_KNOT_VISIBLE:
            if (ctrl) {
                ctrl->set_visible(set);
            }
            break;
        case SP_KNOT_MOUSEOVER:
        case SP_KNOT_DRAGGING:
        case SP_KNOT_SELECTED:
            this->_setCtrlState();
            break;
        case SP_KNOT_GRABBED:
            break;
        default:
            g_assert_not_reached();
            break;
    }
}

// TODO: Look at removing this and setting ctrl parameters directly.
void SPKnot::updateCtrl() {
    if (ctrl) {
        if (size_set) {
            ctrl->set_size(_size);
        }
        ctrl->set_angle(angle);
        ctrl->set_anchor(anchor);
    }

    _setCtrlState();
}

void SPKnot::_setCtrlState() {
    if (ctrl) {
        ctrl->set_normal(this->flags & SP_KNOT_SELECTED);
        if (this->flags & SP_KNOT_DRAGGING) {
            ctrl->set_click();
        } else if (this->flags & SP_KNOT_MOUSEOVER) {
            ctrl->set_hover();
        }
    }
}

void SPKnot::setSize(Inkscape::HandleSize size) {
    _size = size;
    size_set = true;
}

void SPKnot::setAnchor(guint i) {
    anchor = (SPAnchorType)i;
}

void SPKnot::setAngle(double i) {
    angle = i;
}

void SPKnot::setImage(guchar* normal, guchar* mouseover, guchar* dragging, guchar* selected) {
    image[SP_KNOT_STATE_NORMAL] = normal;
    image[SP_KNOT_STATE_MOUSEOVER] = mouseover;
    image[SP_KNOT_STATE_DRAGGING] = dragging;
    image[SP_KNOT_STATE_SELECTED] = selected;
}

void SPKnot::setCursor(SPKnotStateType type, QCursor cursor) {
    _cursors[type] = std::move(cursor);
}

void SPKnot::setTip(Glib::ustring&& tip) {
    _tip = std::move(tip);
}
