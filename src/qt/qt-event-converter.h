// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * Qt6 to Linea CanvasEvent converter.
 *
 * Translates Qt mouse, keyboard, and wheel events into the CanvasEvent
 * format used by Linea's tool/event system.
 */

#ifndef LINEA_EVENTCONVERTER_H
#define LINEA_EVENTCONVERTER_H

#include <QPoint>
#include <memory>
#include <2geom/point.h>

QT_BEGIN_NAMESPACE
class QMouseEvent;
class QTabletEvent;
class QWheelEvent;
class QKeyEvent;
QT_END_NAMESPACE

namespace Linea {
namespace UI::Widget {
class Canvas;
}

struct CanvasEvent;
struct ButtonPressEvent;
struct ButtonReleaseEvent;
struct MotionEvent;
struct KeyPressEvent;
struct KeyReleaseEvent;
struct ScrollEvent;
} // namespace Linea

namespace Linea {

/**
 * Converts Qt events to Linea CanvasEvent structures.
 *
 * This replaces the GTK event translation in the original Canvas widget.
 * The CanvasEvent system is toolkit-agnostic once the events are converted.
 */

// Modifier translation
int convertModifiers(Qt::KeyboardModifiers qtMods);

// Mouse events
std::unique_ptr<Linea::ButtonPressEvent> convertMousePress(QMouseEvent* event, Linea::UI::Widget::Canvas* canvas);
std::unique_ptr<Linea::ButtonReleaseEvent> convertMouseRelease(QMouseEvent* event,
                                                                  Linea::UI::Widget::Canvas* canvas);
std::unique_ptr<Linea::MotionEvent> convertMotion(QMouseEvent* event, Linea::UI::Widget::Canvas* canvas);
std::unique_ptr<Linea::ButtonPressEvent> convertTabletPress(QTabletEvent* event,
                                                               Linea::UI::Widget::Canvas* canvas);
std::unique_ptr<Linea::ButtonReleaseEvent> convertTabletRelease(QTabletEvent* event,
                                                                   Linea::UI::Widget::Canvas* canvas);
std::unique_ptr<Linea::MotionEvent> convertTabletMotion(QTabletEvent* event, Linea::UI::Widget::Canvas* canvas);

// Wheel/scroll event
std::unique_ptr<Linea::ScrollEvent> convertWheel(QWheelEvent* event, Linea::UI::Widget::Canvas* canvas);

// Keyboard events
std::unique_ptr<Linea::KeyPressEvent> convertKeyPress(QKeyEvent* event);
std::unique_ptr<Linea::KeyReleaseEvent> convertKeyRelease(QKeyEvent* event);
bool isTextInputKey(QKeyEvent* event);

} // namespace Linea

#endif // LINEA_EVENTCONVERTER_H
