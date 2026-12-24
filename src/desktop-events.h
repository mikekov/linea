// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Entry points for event distribution
 *
 * Authors:
 *   Lauris Kaplinski <lauris@kaplinski.com>
 *
 * Copyright (C) 1999-2002 authors
 * Copyright (C) 2001-2002 Ximian, Inc.
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef LINEA_DESKTOP_EVENTS_H
#define LINEA_DESKTOP_EVENTS_H

class SPDesktop;
class SPGuide;

namespace Linea {
class CanvasItemGuideLine;
struct CanvasEvent;
namespace UI::Widget {
class Canvas;
}
} // namespace Linea

/* Item handlers */

bool sp_desktop_root_handler(const Linea::CanvasEvent& event, SPDesktop* desktop);

/* Guides */

bool sp_dt_guide_event(const Linea::CanvasEvent& event, Linea::CanvasItemGuideLine* guide_item, SPGuide* guide);

/// Begin dragging an existing guide from outside the normal press handler
/// (e.g. from a ruler drag). Looks up the guide's canvas item for the given
/// canvas, sets drag_type, and grabs it so that subsequent motion/release
/// events are routed to sp_dt_guide_event.
void sp_dt_guide_begin_drag(SPGuide* guide, Linea::UI::Widget::Canvas* canvas, int drag_type);

#endif // LINEA_DESKTOP_EVENTS_H
