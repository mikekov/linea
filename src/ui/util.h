// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Utility functions for UI
 *
 * Authors:
 *   Tavmjong Bah
 *   John Smith
 *   Mike Kowalski
 *
 * Copyright (C) 2013, 2018 Authors
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef UI_UTIL_SEEN
#define UI_UTIL_SEEN

#include <optional>
#include <boost/iterator/iterator_facade.hpp>
#include <cairomm/refptr.h>
#include <cairomm/types.h>
#include <QApplication>
#include <QCursor>
#include <QImage>
#include <QString>
#include <2geom/rect.h>

class SPObject;

namespace Cairo {
class Matrix;
class ImageSurface;
} // namespace Cairo

namespace Linea {
class Pixbuf;
}

namespace Glib {
class ustring;
} // namespace Glib

namespace Linea::Colors {
class Color;
} // namespace Linea::Colors

Glib::ustring ink_ellipsize_text(const Glib::ustring& src, std::size_t maxlen);

namespace Linea::UI {
class DefocusTarget;

void gui_warning(const std::string& msg, QWidget* parent_window = nullptr);

struct NullWidgetSentinel {};

template <typename T>
class SiblingIterator
    : public boost::iterator_facade<
          SiblingIterator<T>, T, boost::bidirectional_traversal_tag> {
public:
    SiblingIterator() = default;
    explicit SiblingIterator(T* widget)
        : _widget(widget) {}

    bool operator == (NullWidgetSentinel) const { return !_widget; };

private:
    T* _widget = nullptr;

    void increment() { _widget = _widget->get_next_sibling(); }
    void decrement() { _widget = _widget->get_prev_sibling(); }
    T& dereference() const { return *_widget; }

    friend class boost::iterator_core_access;
};

template <typename T>
class ParentIterator
    : public boost::iterator_facade<ParentIterator<T>, T, boost::forward_traversal_tag> {
public:
    ParentIterator() = default;
    explicit ParentIterator(T* widget)
        : _widget(widget) {}

    bool operator == (NullWidgetSentinel) const { return !_widget; };

private:
    T* _widget = nullptr;

    void increment() { _widget = _widget->get_parent(); }
    T& dereference() const { return *_widget; }

    friend class boost::iterator_core_access;
};

/// Whether for_each_descendant() will continue or stop after calling Func per child.
enum class ForEachResult {
    _continue, // go on to the next widget
    _break,    // stop here, return current widget
    _skip      // do not recurse into current widget, go to the next one
};

/// Opens the given path with platform-specific tools.
void system_open(const Glib::ustring& path);

[[nodiscard]] bool contains_focus(QWidget& widget);

} // namespace Linea::UI

Geom::IntRect cairo_to_geom(const Cairo::RectangleInt& rect);
Cairo::RectangleInt geom_to_cairo(const Geom::IntRect& rect);
Cairo::Matrix geom_to_cairo(const Geom::Affine& affine);
Geom::IntPoint dimensions(const Cairo::RefPtr<Cairo::ImageSurface>& surface);

// If on Windows, get the native window & set it to DWMA_USE_IMMERSIVE_DARK_MODE
// void set_dark_titlebar(Glib::RefPtr<Gdk::Surface> const &surface, bool is_dark);
unsigned int get_color_value(const Glib::ustring color);

// Parse string that can contain floating point numbers and round them to given precision;
// Used on path data ("d" attribute).
Glib::ustring round_numbers(const Glib::ustring& text, int precision);

// Get a display name for the given object using its type and ID.
// This name can be used if the object's label is not set.
QString get_synthetic_object_name(const SPObject* object);

namespace Linea::UI {

// Qt image conversion function using Cairo surface image object.
// QImage will hold on to surface image sharing its data;
// the surface will be freed when the QImage is destroyed.
QImage cairo_surface_to_qimage(cairo_surface_t* surface);

// Qt widget utilities: drop shadow / overlay panel framing
inline constexpr auto PANEL_BORDER_PREF = "/options/panel-border";

void add_drop_shadow(
    QWidget* widget, int offset_x = 0, int offset_y = 1, int blur_radius = 16, int alpha = 90);

void style_overlay_panel(QWidget* panel, QWidget* container);

struct OverrideCursor {
    OverrideCursor(Qt::CursorShape shape) { QApplication::setOverrideCursor(shape); }
    ~OverrideCursor() { QApplication::restoreOverrideCursor(); }
};

// Pops any active override cursor for the scope; re-applies it on destruction.
// Use while a modal dialog runs inside an operation holding a wait cursor.
struct SuspendOverrideCursor {
    SuspendOverrideCursor() {
        if (auto cursor = QApplication::overrideCursor()) {
            _cursor = *cursor;
            QApplication::restoreOverrideCursor();
        }
    }
    ~SuspendOverrideCursor() {
        if (_cursor) {
            QApplication::setOverrideCursor(*_cursor);
        }
    }

    std::optional<QCursor> _cursor;
};

} // namespace Linea::UI

#endif // UI_UTIL_SEEN
