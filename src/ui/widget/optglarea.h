// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef INKSCAPE_UI_WIDGET_OPTGLAREA_H
#define INKSCAPE_UI_WIDGET_OPTGLAREA_H

// clang-format off
#include <epoxy/gl.h>
// clang-format on

#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QWidget>
#include <cairomm/refptr.h>
#include <cairomm/surface.h>

class QHideEvent;
class QResizeEvent;
class QShowEvent;

namespace Cairo {
class Context;
}

namespace Inkscape::UI::Widget {

/**
 * A widget that can dynamically switch between a QWidget and a QOpenGLWindow.
 * Based on the source code for both widgets.
 */
class OptGLArea
    : public QWidget
    , protected QOpenGLFunctions {
public:
    OptGLArea();
    ~OptGLArea() override;

    /**
     * Set whether OpenGL is enabled. Initially it is disabled. Upon enabling it,
     * create_context will be called as soon as the widget is realized. If
     * context creation fails, OpenGL will be disabled again.
     */
    void set_opengl_enabled(bool);
    bool get_opengl_enabled() const { return opengl_enabled; }

    /**
     * Call before doing any OpenGL operations to make the context current.
     * Automatically done before calling paint_widget().
     */
    void make_current();

    /**
     * Call before rendering to the widget to bind the widget's framebuffer.
     */
    void bind_framebuffer();

    // void snapshot_vfunc(Glib::RefPtr<Gtk::Snapshot> const &snapshot) override;

protected:
    virtual void on_realize();
    virtual void on_unrealize();

    void resizeEvent(QResizeEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;

    // OpenGL lifecycle (invoked by the transient child GLSurface)
    void initializeGL();
    void resizeGL(int w, int h);
    void paintGL();

    QOpenGLContext* context() const;

    /**
     * Reimplement to create the desired OpenGL context. Return nullptr on error.
     */
    // virtual Glib::RefPtr<Gdk::GLContext> create_context() = 0;
    virtual QOpenGLContext* create_context() = 0;

    /**
     * Reimplement to render the widget. When OpenGL is enabled, the Cairo context is used to
     * render to an off-screen surface which is then blitted to the screen.
     * Returns true if rendering was performed, false if the widget is not ready to paint.
     */
    virtual bool paint_widget(const QOpenGLContext&, Cairo::RefPtr<Cairo::Context>& ctx) { return false; }

    /* QT-specific start */
    /**
     * Called after make_current(). Unlike a private GTK GL context, QOpenGLWidget::makeCurrent() rebinds
     * the widget's own framebuffer, so reimplement to discard any cached OpenGL state.
     */
    virtual void on_made_current() {}

    /**
     * Release all OpenGL resources while the current context is still alive (GTK's unrealize).
     * Qt destroys and recreates the context, then calls initializeGL() again, whenever the widget
     * moves to a different window or the window's compositing is reconfigured.
     */
    void unrealize_gl();

    /**
     * Reset the GL state our rendering leaves behind to the defaults. Unlike GTK's private context,
     * QOpenGLWidget does its own GL work (FBO (re)creation, clearing) in this context, and relies on
     * default state; call before letting it do so.
     */
    void restore_default_gl_state();
    /* QT-specific end */

    /* QT-specific start */
    // GTK compatibility stubs
    bool get_realized() const { return _ready; }
    int get_width() const { return width(); }
    int get_height() const { return height(); }
    int get_scale_factor() const { return devicePixelRatio(); }
    // Qt equivalent of GTK's queue_draw()
    void queue_draw();
    void queue_draw_area(int x, int y, int w, int h);
    /* QT-specific end */
private:
    class GLSurface;

    bool opengl_enabled = true;
    bool _ready = false;
    bool _creating_gl_widget = false;

    struct GLState;
    GLSurface* _glWidget = nullptr;
#ifdef __APPLE__
    GLuint _p3_vao = 0;
#endif
    Cairo::RefPtr<Cairo::ImageSurface> _surface;
    std::shared_ptr<GLState> gl;
    QMetaObject::Connection _context_destroyed;

    void ensure_gl_widget();
    void destroy_gl_widget();
    void init_opengl();
    void uninit_opengl();
};

} // namespace Inkscape::UI::Widget

#endif // INKSCAPE_UI_WIDGET_OPTGLAREA_H
