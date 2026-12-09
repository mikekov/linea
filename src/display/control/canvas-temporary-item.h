// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef INKSCAPE_CANVAS_TEMPORARY_ITEM_H
#define INKSCAPE_CANVAS_TEMPORARY_ITEM_H

/*
 * Authors:
 *   Johan Engelen
 *
 * Copyright (C) Johan Engelen 2008 <j.b.c.engelen@utwente.nl>
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include <QTimer>
#include <memory>
#include <sigc++/signal.h>

#include "display/control/canvas-item-ptr.h"

namespace Inkscape {

class CanvasItem;

namespace Display {

/**
 * Provides a class to put a canvasitem temporarily on-canvas.
 */
class TemporaryItem final {
public:
    TemporaryItem(CanvasItem* item, int lifetime_msecs);
    TemporaryItem(const TemporaryItem&) = delete;
    TemporaryItem& operator = (const TemporaryItem&) = delete;
    ~TemporaryItem();

    sigc::signal<void(TemporaryItem*)> signal_timeout;

protected:
    friend class TemporaryItemList;

    CanvasItemPtr<CanvasItem> canvasitem; ///< The item we are holding on to.
    std::unique_ptr<QTimer> _timer;
};

} // namespace Display
} // namespace Inkscape

#endif // INKSCAPE_CANVAS_TEMPORARY_ITEM_H
