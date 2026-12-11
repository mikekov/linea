// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * Inkscape canvas widget.
 */
/*
 * Authors:
 *   Tavmjong Bah
 *   PBS <pbs3141@gmail.com>
 *
 * Copyright (C) 2022 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "canvas.h"

#include <thread>
#include <boost/asio/post.hpp>
#include <boost/asio/thread_pool.hpp>
#include <cairomm/surface.h>
#ifdef _WIN32
#undef DOUBLE_CLICK
#endif
/* GTK-specific start
#include <gtkmm/eventcontrollerfocus.h>
#include <gtkmm/eventcontrollerkey.h>
#include <gtkmm/eventcontrollermotion.h>
#include <gtkmm/eventcontrollerscroll.h>
#include <gdkmm/frameclock.h>
#include <gdkmm/glcontext.h>
#include <gtkmm/applicationwindow.h>
#include <gtkmm/gestureclick.h>
GTK-specific end */
/* QT-specific start */
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QInputMethod>
#include <QInputMethodEvent>
#include <QKeyEvent>
#include <QMetaObject>
#include <QMouseEvent>
#include <QOpenGLContext>
#include <QRect>
#include <QTabletEvent>
#include <QTimer>
#include <QWheelEvent>

#include "qt/qt-event-converter.h"
#include "ui/cursor-utils.h"
/* QT-specific end */

#include "canvas/graphics.h"
#include "canvas/prefs.h"
#include "canvas/stores.h"
#include "canvas/synchronizer.h"
#include "canvas/util.h"
#include "colors/cms/system.h"
#include "colors/cms/transform-surface.h"
#include "desktop-events.h"
#include "desktop.h"
#include "display/control/canvas-item-catchall.h"
#include "display/control/canvas-item-drawing.h"
#include "display/control/canvas-item-group.h"
#include "display/control/snap-indicator.h"
#include "display/drawing.h"
#include "document.h"
#include "events/canvas-event.h"
#include "helper/geom.h"
// #include "ui/controller.h"
#include "canvas/framecheck.h"  // For frame profiling
#include "canvas/updaters.h"    // Update strategies
#include "ui/tools/tool-base.h" // Default cursor
#define framecheck_whole_function(D) \
    auto framecheckobj = D->prefs.debug_framecheck ? FrameCheck::Event(__func__) : FrameCheck::Event();

/*
 *   The canvas is responsible for rendering the SVG drawing with various "control"
 *   items below and on top of the drawing. Rendering is triggered by a call to one of:
 *
 *
 *   * redraw_all()     Redraws the entire canvas by calling redraw_area() with the canvas area.
 *
 *   * redraw_area()    Redraws the indicated area. Use when there is a change that doesn't affect
 *                      a CanvasItem's geometry or size.
 *
 *   * request_update() Redraws after recalculating bounds for changed CanvasItems. Use if a
 *                      CanvasItem's geometry or size has changed.
 *
 *   The first three functions add a request to the Gtk's "idle" list via
 *
 *   * add_idle()       Which causes Gtk to call when resources are available:
 *
 *   * on_idle()        Which sets up the backing stores, divides the area of the canvas that has been marked
 *                      unclean into rectangles that are small enough to render quickly, and renders them outwards
 *                      from the mouse with a call to:
 *
 *   * paint_rect_internal() Which paints the rectangle using paint_single_buffer(). It renders onto a Cairo
 *                           surface "backing_store". After a piece is rendered there is a call to:
 *
 *   * queue_draw_area() A Gtk function for marking areas of the window as needing a repaint, which when
 *                       the time is right calls:
 *
 *   * on_draw()        Which blits the Cairo surface to the screen.
 *
 *   The other responsibility of the canvas is to determine where to send GUI events. It does this
 *   by determining which CanvasItem is "picked" and then forwards the events to that item. Not all
 *   items can be picked. As a last resort, the "CatchAll" CanvasItem will be picked as it is the
 *   lowest CanvasItem in the stack (except for the "root" CanvasItem). With a small be of work, it
 *   should be possible to make the "root" CanvasItem a "CatchAll" eliminating the need for a
 *   dedicated "CatchAll" CanvasItem. There probably could be efficiency improvements as some
 *   items that are not pickable probably should be which would save having to effectively pick
 *   them "externally" (e.g. gradient CanvasItemCurves).
 */

namespace Inkscape::UI::Widget {
namespace {

/*
 * Utilities
 */

// Convert an integer received from preferences into an Updater enum.
auto pref_to_updater(int index) {
    constexpr auto arr =
        std::array{Updater::Strategy::Responsive, Updater::Strategy::FullRedraw, Updater::Strategy::Multiscale};
    assert(1 <= index && index <= arr.size());
    return arr[index - 1];
}

std::optional<Antialiasing> get_antialiasing_override(bool enabled) {
    if (enabled) {
        // Default antialiasing, controlled by SVG elements.
        return {};
    } else {
        // Force antialiasing off.
        return Antialiasing::None;
    }
}

// Represents the raster data and location of an in-flight tile (one that is drawn, but not yet pasted into the stores).
struct Tile {
    Fragment fragment;
    Cairo::RefPtr<Cairo::ImageSurface> surface;
    Cairo::RefPtr<Cairo::ImageSurface> outline_surface;
};

// The urgency with which the async redraw process should exit.
enum class AbortFlags : int {
    None = 0,
    Soft = 1, // exit if reached prerender phase
    Hard = 2  // exit in any phase
};

// A copy of all the data the async redraw process needs access to, along with its internal state.
struct RedrawData {
    // Data on what/how to draw.
    Geom::IntPoint mouse_loc;
    Geom::IntRect visible;
    Fragment store;
    bool decoupled_mode;
    Cairo::RefPtr<Cairo::Region> snapshot_drawn;
    std::shared_ptr<Colors::CMS::TransformSurface> cms_transform;

    // Saved prefs
    int coarsener_min_size;
    int coarsener_glue_size;
    double coarsener_min_fullness;
    int tile_size;
    int preempt;
    int margin;
    std::optional<int> redraw_delay;
    int render_time_limit;
    int numthreads;
    bool background_in_stores_required;
    uint64_t page, desk;
    bool debug_framecheck;
    bool debug_show_redraw;

    // State
    std::mutex mutex;
    gint64 start_time;
    int numactive;
    int phase;
    Geom::OptIntRect vis_store;

    Geom::IntRect bounds;
    Cairo::RefPtr<Cairo::Region> clean;
    bool interruptible;
    bool preemptible;
    std::vector<Geom::IntRect> rects;
    int effective_tile_size;

    // Results
    std::mutex tiles_mutex;
    std::vector<Tile> tiles;
    bool timeoutflag;

    // Return comparison object for sorting rectangles by distance from mouse point.
    auto getcmp() const {
        return [mouse_loc = mouse_loc](const Geom::IntRect& a, const Geom::IntRect& b) {
            return a.distanceSq(mouse_loc) > b.distanceSq(mouse_loc);
        };
    }
};

} // namespace

/*
 * Implementation class
 */

class CanvasPrivate {
public:
    friend class Canvas;
    Canvas* q;
    CanvasPrivate(Canvas* q)
        : q(q)
        , stores(prefs) {}

    // Lifecycle
    bool active = false;
    void activate();
    void deactivate();

    // CanvasItem tree
    std::optional<CanvasItemContext> canvasitem_ctx;

    // Preferences
    Prefs prefs;

    // Stores
    Stores stores;
    void handle_stores_action(Stores::Action action);

    // Invalidation
    std::unique_ptr<Updater> updater;         // Tracks the unclean region and decides how to redraw it.
    Cairo::RefPtr<Cairo::Region> invalidated; // Buffers invalidations while the updater is in use by the background
                                              // process.

    // Graphics state; holds all the graphics resources, including the drawn content.
    std::unique_ptr<Graphics> graphics;
    void activate_graphics();
    void deactivate_graphics();

    // Redraw process management.
    bool redraw_active = false;
    bool redraw_requested = false;
    sigc::connection schedule_redraw_conn;
    bool schedule_redraw_queued = false;
    void schedule_redraw(bool instant = false);
    void launch_redraw();
    void after_redraw();
    void commit_tiles();

    // Event handling.
    bool process_event(CanvasEvent& event);
    CanvasItem* find_item_at(Geom::Point pt);
    bool repick();
    bool emit_event(CanvasEvent& event);
    void ensure_geometry_uptodate();
    CanvasItem* pre_scroll_grabbed_item;
    unsigned unreleased_presses = 0;
    bool delayed_leave_event = false;

    // Various state affecting what is drawn.
    uint32_t desk = 0xffffffff; // The background colour, with the alpha channel used to control checkerboard.
    uint32_t shadow = 0x00000000;
    uint32_t page = 0xffffffff; // The page colour, also with alpha channel used to control checkerboard.
    float shadow_width = 0;

    bool clip_to_page = false;                              // Whether to enable clip-to-page mode.
    PageInfo pi;                                            // The list of page rectangles.
    std::optional<Geom::PathVector> calc_page_clip() const; // Union of the page rectangles if in clip-to-page mode,
                                                            // otherwise no clip.

    double scale_factor = 1; // The device scale the stores are drawn at; may be fractional.

    RenderMode render_mode = RenderMode::NORMAL;
    SplitMode split_mode = SplitMode::NORMAL;

    bool outlines_enabled = false; // Whether to enable the outline layer.
    bool outlines_required() const {
        return split_mode != SplitMode::NORMAL || render_mode == RenderMode::OUTLINE_OVERLAY;
    }

    bool background_in_stores_enabled = false; // Whether the page and desk should be drawn into the stores/tiles; if
                                               // not then transparency is used instead.
    bool background_in_stores_required() const {
        return !q->get_opengl_enabled() && SP_RGBA32_A_U(page) == 255 && SP_RGBA32_A_U(desk) == 255;
    } // Enable solid colour optimisation if both page and desk are solid (as opposed to checkerboard).

    // Async redraw process.
    std::optional<boost::asio::thread_pool> pool;
    int numthreads;
    int get_numthreads() const;

    Synchronizer sync;
    RedrawData rd;
    std::atomic<int> abort_flags;

    void init_tiler();
    bool init_redraw();
    bool end_redraw(); // returns true to indicate further redraw cycles required
    void process_redraw(const Geom::IntRect& bounds, Cairo::RefPtr<Cairo::Region> clean, bool interruptible = true,
                        bool preemptible = true);
    void render_tile(int debug_id);
    void paint_rect(const Geom::IntRect& rect);
    void paint_single_buffer(const Cairo::RefPtr<Cairo::ImageSurface>& surface, const Geom::IntRect& rect,
                             bool need_background, bool outline_pass);
    void paint_error_buffer(const Cairo::RefPtr<Cairo::ImageSurface>& surface);

    // Trivial overload of GtkWidget function.
    void queue_draw_area(const Geom::IntRect& rect);

    // For tracking the last known mouse position. (The function Gdk::Window::get_device_position cannot be used because
    // of slow X11 round-trips. Remove this workaround when X11 dies.)
    std::optional<Geom::Point> last_mouse;

    // For tracking the old size during resize.
    Geom::IntPoint old_dimensions;

    // Auto-scrolling.
    std::optional<guint> tick_callback;
    std::optional<gint64> last_time;
    /* QT-specific start */
    std::unique_ptr<QTimer> tick_timer;
    std::unique_ptr<QElapsedTimer> frame_timer;
    /* QT-specific end */
    Geom::Point strain;
    Geom::Point displacement, velocity;
    void autoscroll_begin(const Geom::Point& to);
    void autoscroll_end();

    // QT specific:
    // Intermediate FBO that GLGraphics composites into (it requires COLOR_ATTACHMENT0)
    GLuint _widgetFbo = 0;
    GLuint _widgetColorRb = 0; // renderbuffer — avoids Metal glTexImage2D restrictions
    GLuint _widgetStencil = 0;
    int _widgetFboW = 0;
    int _widgetFboH = 0;
    uint32_t _pageColor = 0xffffffff;
    uint32_t _deskColor = 0xd4d4d4ff;
    uint32_t _borderColor = 0x00000040;
};

/*
 * Lifecycle
 */

Canvas::Canvas()
    : d(std::make_unique<CanvasPrivate>(this)) {
    /* GTK-specific start
    set_name("InkscapeCanvas");

    // Events
    auto const scroll = Gtk::EventControllerScroll::create();
    scroll->set_flags(Gtk::EventControllerScroll::Flags::BOTH_AXES);
    scroll->signal_scroll().connect([this, &scroll = *scroll](auto &&...args) { return on_scroll(scroll, args...); },
    true); add_controller(scroll);

    unsigned const MAX_BUTTON = 5;
    for (unsigned int i = 1; i <= MAX_BUTTON; i++) {
        auto const click = Gtk::GestureClick::create();
        // Intentionally use separate gestures for each button instead of common one with set_button(0)
        // For sequence Left_down, Middle_down, Middle_up, Left_down the common mode would produce:
        // pressed(left), cancelled, unpaired_release(middle), unpaired_release(left)
        // The middle click interrupts gesture but doesn't produce a button down event.
        // With separate gestures second click still interrupts first one but the pressed signal doesn't get lost.
        click->set_button(i);
        click->signal_pressed().connect(
            Controller::use_state([this](auto &&...args) { return on_button_pressed(args...); }, *click));
        click->signal_released().connect(Controller::use_state(
            [this](Gtk::GestureClick &gesture, auto &&...args) {
                return on_button_released(gesture, args..., gesture.get_current_button());
            },
            *click));
        // smallest deviation from normal flow will interrupt gesture and classify release as unpaired
        click->signal_unpaired_release().connect(
            [this, i, &controller = *click](double x, double y, guint button, Gdk::EventSequence *) {
                if (i == button) {
                    on_button_released(controller, 0, x, y, button);
                }
            });
        add_controller(click);
    }

    auto const key = Gtk::EventControllerKey::create();
    key->signal_key_pressed().connect([this, &key = *key](auto &&...args) { return on_key_pressed(key, args...); },
    true); key->signal_key_released().connect([this, &key = *key](auto &&...args) { on_key_released(key, args...); });
    add_controller(key);

    auto const motion = Gtk::EventControllerMotion::create();
    motion->signal_enter().connect([this, &motion = *motion](auto &&...args) { on_enter(motion, args...); });
    motion->signal_motion().connect([this, &motion = *motion](auto &&...args) { on_motion(motion, args...); });
    motion->signal_leave().connect([this, &motion = *motion](auto &&...args) { on_leave(motion, args...); });
    add_controller(motion);

    auto const focus = Gtk::EventControllerFocus::create();
    focus->set_propagation_phase(Gtk::PropagationPhase::BUBBLE);
    focus->signal_enter().connect(sigc::mem_fun(*this, &Canvas::on_focus_in));
    focus->signal_leave().connect(sigc::mem_fun(*this, &Canvas::on_focus_out));
    add_controller(focus);

    // Updater
    GTK-specific end */
    /* QT-specific start */
    // Qt: Events handled via virtual event() method override
    // Updater
    /* QT-specific end */
    d->updater = Updater::create(pref_to_updater(d->prefs.update_strategy));
    d->updater->reset();
    d->invalidated = Cairo::Region::create();

    // Preferences
    d->prefs.grabsize.action = [this] { d->canvasitem_ctx->root()->update_canvas_item_ctrl_sizes(d->prefs.grabsize); };
    d->prefs.debug_show_unclean.action = [this] { queue_draw(); };
    d->prefs.debug_show_clean.action = [this] { queue_draw(); };
    d->prefs.debug_disable_redraw.action = [this] { d->schedule_redraw(); };
    d->prefs.debug_sticky_decoupled.action = [this] { d->schedule_redraw(); };
    d->prefs.debug_animate.action = [this] { queue_draw(); };
    d->prefs.outline_overlay_opacity.action = [this] { queue_draw(); };
    d->prefs.softproof.action = [this] {
        set_cms_transform();
        redraw_all();
    };
    d->prefs.displayprofile.action = [this] {
        set_cms_transform();
        redraw_all();
    };
    d->prefs.request_opengl.action = [this] {
        if (get_realized()) {
            d->deactivate();
            d->deactivate_graphics();
            set_opengl_enabled(d->prefs.request_opengl);
            d->updater->reset();
            d->activate_graphics();
            d->activate();
        }
    };
    d->prefs.pixelstreamer_method.action = [this] {
        if (get_realized() && get_opengl_enabled()) {
            d->deactivate();
            d->deactivate_graphics();
            d->activate_graphics();
            d->activate();
        }
    };
    d->prefs.numthreads.action = [this] {
        const int new_numthreads = d->get_numthreads();
        if (!d->pool) {
            d->numthreads = new_numthreads;
            return;
        }
        if (!d->active) return;
        if (d->numthreads == new_numthreads) return;
        d->numthreads = new_numthreads;
        d->deactivate();
        d->deactivate_graphics();
        d->pool.emplace(d->numthreads);
        d->activate_graphics();
        d->activate();
    };

    // Canvas item tree
    d->canvasitem_ctx.emplace(this);

    // Split view.
    _split_direction = SplitDirection::EAST;
    _split_frac = {0.5, 0.5};

    // CMS  Set initial CMS transform.
    set_cms_transform();
    // If we have monitor dependence: signal_map().connect([this]() { this->set_cms_transform(); });

    /* GTK-specific start
    // Recreate stores on HiDPI change.
    property_scale_factor().signal_changed().connect([this] { d->schedule_redraw(); });

    // OpenGL switch.
    set_opengl_enabled(d->prefs.request_opengl);
    GTK-specific end */
    /* QT-specific start */
    setMouseTracking(true); // make mouse move fire even without button pressed
    setTabletTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    // disable IM, or else OS will keep on hiding mouse cursor when some keys are pressed
    setAttribute(Qt::WA_InputMethodEnabled, false); // disable input method (IM) events by default
    // Note: do NOT set WA_AcceptTouchEvents — it suppresses QNativeGestureEvent
    // (pinch zoom) on macOS by consuming the raw touch sequence instead.
    // Qt: HiDPI handling done via devicePixelRatio()

    // OpenGL switch.
    set_opengl_enabled(d->prefs.request_opengl);
    /* QT-specific end */

    /* QT-specific start */
    // Async redraw process. The pool itself is created on realize and released on
    // unrealize so hidden canvases don't keep worker threads alive.
    d->numthreads = d->get_numthreads();
    /* QT-specific end */

    d->sync.connectExit([this] { d->after_redraw(); });

    // QT specific
    d->sync.set_post_to_main([this](std::function<void()> f) {
        QMetaObject::invokeMethod(this, [this, f]() { f(); }, Qt::QueuedConnection);
    });
    setupCanvasItems();
}

int CanvasPrivate::get_numthreads() const {
    if (int n = prefs.numthreads; n > 0) {
        // First choice is the value set in preferences.
        return n;
    } else if (int n = std::thread::hardware_concurrency(); n > 0) {
        // If not set, use the number of processors minus one. (Using all of them causes stuttering.)
        return n == 1 ? 1 : n - 1;
    } else {
        // If not reported, use a sensible fallback.
        return 4;
    }
}

// Graphics becomes active when the widget is realized.
void CanvasPrivate::activate_graphics() {
    if (q->get_opengl_enabled()) {
        q->make_current();
    }
    if (q->get_opengl_enabled()) {
        graphics = Graphics::create_gl(prefs, stores, pi);
    } else {
        graphics = Graphics::create_cairo(prefs, stores, pi);
    }
    stores.set_graphics(graphics.get());
    stores.reset();
}

// After graphics becomes active, the canvas becomes active when additionally a drawing is set.
void CanvasPrivate::activate() {
    q->_left_grabbed_item = false;
    q->_all_enter_events = false;
    q->_is_dragging = false;
    q->_state = 0;

    q->_current_canvas_item = nullptr;
    q->_current_canvas_item_new = nullptr;
    q->_grabbed_canvas_item = nullptr;
    q->_grabbed_event_mask = {};
    pre_scroll_grabbed_item = nullptr;

    // Drawing
    q->_need_update = true;

    // Split view
    q->_split_dragging = false;

    active = true;

    schedule_redraw(true);
}

void CanvasPrivate::deactivate() {
    active = false;

    if (redraw_active) {
        if (schedule_redraw_conn || schedule_redraw_queued) {
            // In first link in chain, from schedule_redraw() to launch_redraw(). Break the link and exit.
            schedule_redraw_conn.disconnect();
            schedule_redraw_queued = false;
        } else {
            // Otherwise, the background process is running. Interrupt the signal chain at exit.
            abort_flags.store((int)AbortFlags::Hard, std::memory_order_relaxed);
            if (prefs.debug_logging) std::cout << "Hard exit request" << std::endl;
            sync.waitForExit();

            // Unsnapshot the CanvasItems and DrawingItems.
            canvasitem_ctx->unsnapshot();
            q->_drawing->unsnapshot();
        }

        redraw_active = false;
        redraw_requested = false;
        assert(!schedule_redraw_conn);
    }
}

void CanvasPrivate::deactivate_graphics() {
    if (q->get_opengl_enabled()) q->make_current();
    commit_tiles();
    stores.set_graphics(nullptr);
    graphics.reset();
}

Canvas::~Canvas() {
    // Handle missed unrealisation due to new GTK4 lifetimes allowing C object to persist.
    if (d->active) d->deactivate();
    if (d->graphics) d->deactivate_graphics();

    // Remove entire CanvasItem tree.
    d->canvasitem_ctx.reset();
}

void Canvas::set_drawing(Drawing* drawing) {
    if (d->active && !drawing) d->deactivate();
    _drawing = drawing;
    if (_drawing) {
        _drawing->setRenderMode(_render_mode == RenderMode::OUTLINE_OVERLAY ? RenderMode::NORMAL : _render_mode);
        _drawing->setColorMode(_color_mode);
        _drawing->setOutlineOverlay(d->outlines_required());
        _drawing->setAntialiasingOverride(get_antialiasing_override(_antialiasing_enabled));
    }
    if (!d->active && get_realized() && drawing) d->activate();
}

CanvasItemGroup* Canvas::get_canvas_item_root() const {
    return d->canvasitem_ctx->root();
}

void Canvas::on_realize() {
    parent_type::on_realize();
    /* QT-specific start */
    if (!d->pool) {
        d->pool.emplace(d->numthreads);
    }
    /* QT-specific end */
    d->activate_graphics();
    if (_drawing) d->activate();
}

void Canvas::on_unrealize() {
    if (_drawing) d->deactivate();
    d->deactivate_graphics();
    /* QT-specific start */
    d->pool.reset();
    /* QT-specific end */
    parent_type::on_unrealize();
}

/* GTK-specific start
void Canvas::blink() {
    get_style_context()->add_class("snapshot");
    if (blinking) return;
    blinking = Glib::signal_timeout().connect([this] {
        this->get_style_context()->remove_class("snapshot");
        return false;
    }, 300);
}
GTK-specific end */

/* QT-specific start */
// Qt: No explicit realize/unrealize needed - handled by QOpenGLWindow lifecycle
void Canvas::blink() {
    // Qt: TODO - implement blink effect
}
/* QT-specific end */

/*
 * Redraw process managment
 */

// Schedule another redraw iteration to take place, waiting for the current one to finish if necessary.
void CanvasPrivate::schedule_redraw(bool instant) {
    if (!active) {
        // We can safely discard calls until active, because we will call this again later in activate().
        return;
    }

    if (q->get_width() == 0 || q->get_height() == 0) {
        // Similarly, we can safely discard calls until we are assigned a valid size,
        // because we will call this again when that happens in size_allocate_vfunc().
        return;
    }
    // Ensure another iteration is performed if one is in progress.
    redraw_requested = true;
    if (redraw_active) {
        if ((schedule_redraw_conn || schedule_redraw_queued) && instant) {
            // skip a scheduled redraw and launch it instantly
        } else {
            return;
        }
    }

    redraw_active = true;

    auto callback = [this] {
        if (!schedule_redraw_queued) return;

        if (q->get_opengl_enabled()) {
            q->make_current();
        }

        if (prefs.debug_logging) std::cout << "Redraw start" << std::endl;
        launch_redraw();
        schedule_redraw_queued = false;
    };

    if (instant) {
        schedule_redraw_conn.disconnect();
        schedule_redraw_queued = true;
        callback();
    } else {
        assert(!schedule_redraw_conn);
        /* GTK-specific start
        schedule_redraw_conn = Glib::signal_idle().connect([=] { callback(); return false; });
        // Note: Any higher priority than default results in competition with other idle callbacks,
        // causing flickering snap indicators - https://gitlab.com/inkscape/inkscape/-/issues/4242
        GTK-specific end */
        /* QT-specific start */
        // Qt: Use QMetaObject::invokeMethod for idle-like behavior
        schedule_redraw_queued = QMetaObject::invokeMethod(q, callback, Qt::QueuedConnection);
        /* QT-specific end */
    }
}

// Update state and launch redraw process in background. Requires a current OpenGL context.
void CanvasPrivate::launch_redraw() {
    assert(redraw_active);
    if (q->_render_mode != render_mode) {
        if ((render_mode == RenderMode::OUTLINE_OVERLAY) != (q->_render_mode == RenderMode::OUTLINE_OVERLAY) &&
            !q->get_opengl_enabled()) {
            q->queue_draw(); // Clear the whitewash effect, an artifact of cairo mode.
        }
        render_mode = q->_render_mode;
        q->_drawing->setRenderMode(render_mode == RenderMode::OUTLINE_OVERLAY ? RenderMode::NORMAL : render_mode);
        q->_drawing->setOutlineOverlay(outlines_required());
    }

    if (q->_split_mode != split_mode) {
        q->queue_draw(); // Clear the splitter overlay.
        split_mode = q->_split_mode;
        q->_drawing->setOutlineOverlay(outlines_required());
    }

    // Determine whether the rendering parameters have changed, and trigger full store recreation if so.
    if ((outlines_required() && !outlines_enabled) || scale_factor != q->get_scale_factor()) {
        stores.reset();
    }

    outlines_enabled = outlines_required();
    scale_factor = q->get_scale_factor();

    graphics->set_outlines_enabled(outlines_enabled);
    graphics->set_scale_factor(scale_factor);

    /*
     * Update state.
     */

    // Page information.
    pi.pages.clear();
    canvasitem_ctx->root()->visit_page_rects([this](auto& rect) { pi.pages.emplace_back(rect); });

    graphics->set_colours(page, desk, shadow);
    graphics->set_shadow_size(shadow_width);
    graphics->set_background_in_stores(background_in_stores_required());

    q->_drawing->setClip(calc_page_clip());

    // Stores.
    auto world_area = q->get_area_world();
    handle_stores_action(stores.update(Fragment{q->_affine, world_area}));
    // Geometry.
    const bool yaxisdown = q->_desktop ? q->_desktop->yaxisdown() : true;
    const bool affine_changed = canvasitem_ctx->affine() != stores.store().affine;
    const bool yaxisdown_changed = canvasitem_ctx->yaxisdown() != yaxisdown;
    if (q->_need_update || affine_changed || yaxisdown_changed) {
        FrameCheck::Event fc;
        if (prefs.debug_framecheck) fc = FrameCheck::Event("update");
        q->_need_update = false;
        canvasitem_ctx->setAffine(stores.store().affine);
        canvasitem_ctx->setYaxisdown(yaxisdown);
        canvasitem_ctx->root()->update(affine_changed);
    }

    // Update strategy.
    const auto strategy = pref_to_updater(prefs.update_strategy);
    if (updater->get_strategy() != strategy) {
        auto new_updater = Updater::create(strategy);
        new_updater->clean_region = std::move(updater->clean_region);
        updater = std::move(new_updater);
    }

    updater->mark_dirty(invalidated);
    invalidated = Cairo::Region::create();

    updater->next_frame();

    /*
     * Launch redraw process in background.
     */

    // If asked to, don't paint anything and instead halt the redraw process.
    if (prefs.debug_disable_redraw) {
        redraw_active = false;
        return;
    }

    redraw_requested = false;

    // Snapshot the CanvasItems and DrawingItems.
    canvasitem_ctx->snapshot();
    q->_drawing->snapshot();

    // Get the mouse position in screen space.
    rd.mouse_loc = last_mouse.value_or(Geom::Point(q->get_dimensions()) / 2).round();

    // Map the mouse to canvas space.
    rd.mouse_loc += q->_pos; //.round();
    if (stores.mode() == Stores::Mode::Decoupled) {
        rd.mouse_loc = (Geom::Point(rd.mouse_loc) * q->_affine.inverse() * stores.store().affine).round();
    }

    // Get the visible rect.
    rd.visible = q->get_area_world();
    if (stores.mode() == Stores::Mode::Decoupled) {
        rd.visible =
            (Geom::Parallelogram(rd.visible) * q->_affine.inverse() * stores.store().affine).bounds().roundOutwards();
    }

    // Get other misc data.
    rd.store = Fragment{stores.store().affine, stores.store().rect};
    rd.decoupled_mode = stores.mode() == Stores::Mode::Decoupled;
    rd.coarsener_min_size = prefs.coarsener_min_size;
    rd.coarsener_glue_size = prefs.coarsener_glue_size;
    rd.coarsener_min_fullness = prefs.coarsener_min_fullness;
    rd.tile_size = prefs.tile_size;
    rd.preempt = prefs.preempt;
    rd.margin = prefs.prerender;
    rd.redraw_delay = prefs.debug_delay_redraw ? std::make_optional<int>(prefs.debug_delay_redraw_time) : std::nullopt;
    rd.render_time_limit = prefs.render_time_limit;
    rd.numthreads = get_numthreads();
    rd.background_in_stores_required = background_in_stores_required();
    rd.page = page;
    rd.desk = desk;
    rd.debug_framecheck = prefs.debug_framecheck;
    rd.debug_show_redraw = prefs.debug_show_redraw;

    rd.snapshot_drawn = stores.snapshot().drawn ? stores.snapshot().drawn->copy() : Cairo::RefPtr<Cairo::Region>();
    if (q->_cms_active) {
        rd.cms_transform = q->_cms_transform;
    }

    abort_flags.store((int)AbortFlags::None, std::memory_order_relaxed);

    boost::asio::post(*pool, [this] { init_tiler(); });
}

void CanvasPrivate::after_redraw() {
    assert(redraw_active);

    // Unsnapshot the CanvasItems and DrawingItems.
    canvasitem_ctx->unsnapshot();
    q->_drawing->unsnapshot();

    // Process any geometry updates from deferred changes
    ensure_geometry_uptodate();

    // OpenGL context needed for commit_tiles(), stores.finished_draw(), and launch_redraw().
    if (q->get_opengl_enabled()) {
        q->make_current();
    }

    // Commit tiles before stores.finished_draw() to avoid changing stores while tiles are still pending.
    commit_tiles();

    // Handle any pending stores action.
    bool stores_changed = false;
    if (!rd.timeoutflag) {
        const auto ret = stores.finished_draw(Fragment{q->_affine, q->get_area_world()});
        handle_stores_action(ret);
        if (ret != Stores::Action::None) {
            stores_changed = true;
        }
    }

    // Relaunch or stop as necessary.
    if (rd.timeoutflag || redraw_requested || stores_changed) {
        if (prefs.debug_logging) std::cout << "Continuing redrawing" << std::endl;
        redraw_requested = false;
        launch_redraw();
    } else {
        if (prefs.debug_logging) std::cout << "Redraw exit" << std::endl;
        redraw_active = false;
    }
}

void CanvasPrivate::handle_stores_action(Stores::Action action) {
    switch (action) {
        case Stores::Action::Recreated:
            // Set everything as needing redraw.
            invalidated->do_union(geom_to_cairo(stores.store().rect));
            updater->reset();

            if (prefs.debug_show_unclean) q->queue_draw();
            break;

        case Stores::Action::Shifted:
            invalidated->intersect(geom_to_cairo(stores.store().rect));
            updater->intersect(stores.store().rect);

            if (prefs.debug_show_unclean) q->queue_draw();
            break;

        default:
            break;
    }

    if (action != Stores::Action::None) {
        q->_drawing->setCacheLimit(stores.store().rect);
    }
}

// Commit all in-flight tiles to the stores. Requires a current OpenGL context (for graphics->draw_tile).
void CanvasPrivate::commit_tiles() {
    framecheck_whole_function(this)

        decltype(rd.tiles) tiles;

    {
        auto lock = std::lock_guard(rd.tiles_mutex);
        tiles = std::move(rd.tiles);
    }

    for (auto& tile : tiles) {
        // Paste tile content onto stores.
        graphics->draw_tile(tile.fragment, std::move(tile.surface), std::move(tile.outline_surface));

        // Add to drawn region.
        assert(stores.store().rect.contains(tile.fragment.rect));
        stores.mark_drawn(tile.fragment.rect);

        // Get the rectangle of screen-space needing repaint.
        Geom::IntRect repaint_rect;
        if (stores.mode() == Stores::Mode::Normal) {
            // Simply translate to get back to screen space.
            repaint_rect = tile.fragment.rect - q->_pos;
        } else {
            // Transform into screen space, take bounding box, and round outwards.
            auto pl = Geom::Parallelogram(tile.fragment.rect);
            pl *= stores.store().affine.inverse() * q->_affine;
            pl *= Geom::Translate(-q->_pos);
            repaint_rect = pl.bounds().roundOutwards();
        }

        // Check if repaint is necessary - some rectangles could be entirely off-screen.
        auto screen_rect = Geom::IntRect({0, 0}, q->get_dimensions());
        if ((repaint_rect & screen_rect).regularized()) {
            // Schedule repaint.
            queue_draw_area(repaint_rect);
        }
    }
}

/*
 * Auto-scrolling
 */

static Geom::Point cap_length(const Geom::Point& pt, double max) {
    const auto r = pt.length();
    return r <= max ? pt : pt * (max / r);
}

static double profile(double r) {
    constexpr double max_speed = 30.0;
    constexpr double max_distance = 25.0;
    return std::clamp(Geom::sqr(r / max_distance) * max_speed, 1.0, max_speed);
}

static Geom::Point apply_profile(const Geom::Point& pt) {
    const auto r = pt.length();
    if (r <= Geom::EPSILON) return {};
    return pt * profile(r) / r;
}

void CanvasPrivate::autoscroll_begin(const Geom::Point& to) {
    if (!q->_desktop) {
        return;
    }

    const auto rect = expandedBy(Geom::Rect({}, q->get_dimensions()), -(int)prefs.autoscrolldistance);
    strain = to - rect.clamp(to);

    if (strain == Geom::Point(0, 0) || tick_callback) {
        return;
    }

    /* GTK-specific start
    tick_callback = q->add_tick_callback([this] (Glib::RefPtr<Gdk::FrameClock> const &clock) {
        auto timings = clock->get_current_timings();
        auto const t = timings->get_frame_time();
        double dt;
        if (last_time) {
            dt = t - *last_time;
        } else {
            dt = timings->get_refresh_interval();
        }
        last_time = t;
        dt *= 60.0 / 1e6 * prefs.autoscrollspeed;

        bool const strain_zero = strain == Geom::Point(0, 0);

        if (strain.x() * velocity.x() < 0) velocity.x() = 0;
        if (strain.y() * velocity.y() < 0) velocity.y() = 0;
        auto const tgtvel = apply_profile(strain);
        auto const max_accel = strain_zero ? 3 : 2;
        velocity += cap_length(tgtvel - velocity, max_accel * dt);
        displacement += velocity * dt;
        auto const dpos = displacement.round();
        q->_desktop->scroll_relative(-dpos);
        displacement -= dpos;

        if (last_mouse) {
            ensure_geometry_uptodate();
            auto event = MotionEvent();
            event.modifiers = q->_state;
            event.pos = *last_mouse;
            emit_event(event);
        }

        if (strain_zero && velocity.length() <= 0.1) {
            tick_callback = {};
            last_time = {};
            displacement = velocity = {};
            return false;
        }

        return true;
    });
    GTK-specific end */
    /* QT-specific start */
    // Qt: Use QTimer for tick callback and QElapsedTimer for frame timing
    if (!tick_timer) {
        tick_timer = std::make_unique<QTimer>(q);
        tick_timer->setTimerType(Qt::PreciseTimer);
        frame_timer = std::make_unique<QElapsedTimer>();
        QObject::connect(tick_timer.get(), &QTimer::timeout, q, [this]() {
            // Calculate dt using QElapsedTimer (similar to Gdk::FrameClock)
            qint64 t = frame_timer->elapsed();
            double dt;
            if (last_time) {
                dt = t - *last_time;
            } else {
                dt = 16.67; // Default 60fps ~16.67ms
            }
            last_time = t;
            dt *= 60.0 / 1e3 * prefs.autoscrollspeed; // Qt uses ms not us, so 1e3 not 1e6

            const bool strain_zero = strain == Geom::Point(0, 0);

            if (strain.x() * velocity.x() < 0) velocity.x() = 0;
            if (strain.y() * velocity.y() < 0) velocity.y() = 0;
            const auto tgtvel = apply_profile(strain);
            const auto max_accel = strain_zero ? 3 : 2;
            velocity += cap_length(tgtvel - velocity, max_accel * dt);
            displacement += velocity * dt;
            const auto dpos = displacement.round();
            q->_desktop->scroll_relative(-dpos);
            displacement -= dpos;

            if (last_mouse) {
                ensure_geometry_uptodate();
                auto event = MotionEvent();
                event.modifiers = q->_state;
                event.pos = *last_mouse;
                emit_event(event);
            }

            if (strain_zero && velocity.length() <= 0.1) {
                tick_timer->stop();
                tick_callback = {};
                last_time = {};
                displacement = velocity = {};
                return;
            }

            // Continue ticking (timer is already repeating)
        });
    }

    frame_timer->restart();
    last_time = {};
    tick_timer->start(16); // ~60fps
    tick_callback = 1;
    /* QT-specific end */
}

void CanvasPrivate::autoscroll_end() {
    strain = {};
}

// Allow auto-scrolling to take place if the mouse reaches the edge.
// The effect wears off when the mouse is next released.
void Canvas::enable_autoscroll() {
    if (d->last_mouse) {
        d->autoscroll_begin(*d->last_mouse);
    } else {
        d->autoscroll_end();
    }
}

/*
 * Event handling
 */

/* GTK-specific start
bool Canvas::on_scroll(Gtk::EventControllerScroll const &controller, double dx, double dy)
{
    auto gdkevent = controller.get_current_event();
    _state = (int)controller.get_current_event_state();

    auto event = ScrollEvent();
    event.modifiers = _state;
    event.device = controller.get_current_event_device();
    event.delta = { dx, dy };
    event.unit = controller.get_unit();
    event.extinput = extinput_from_gdkevent(*gdkevent);

    return d->process_event(event);
}

Gtk::EventSequenceState Canvas::on_button_pressed(Gtk::GestureClick const &controller,
                                                  int n_press, double x, double y)
{
    _state = (int)controller.get_current_event_state();
    d->last_mouse = Geom::Point(x, y);
    d->unreleased_presses |= 1 << controller.get_current_button();

    grab_focus();

    if (controller.get_current_button() == 3) {
        _drawing->getCanvasItemDrawing()->set_sticky(_state & INK_SHIFT_MASK);
    }

    // Drag the split view controller.
    if (_split_mode == SplitMode::SPLIT && _hover_direction != SplitDirection::NONE) {
        if (n_press == 1) {
            _split_dragging = true;
            _split_drag_start = Geom::IntPoint(x, y);
            return Gtk::EventSequenceState::CLAIMED;
        } else if (n_press == 2) {
            _split_direction = _hover_direction;
            _split_dragging = false;
            queue_draw();
            return Gtk::EventSequenceState::CLAIMED;
        }
    }

    auto event = ButtonPressEvent();
    event.modifiers = _state;
    event.device = controller.get_current_event_device();
    event.orig_pos = *d->last_mouse;
    event.button = controller.get_current_button();
    event.time = controller.get_current_event_time();
    event.num_press = 1;
    event.extinput = extinput_from_gdkevent(*controller.get_current_event());

    bool result = d->process_event(event);

    if (n_press > 1) {
        event.num_press = n_press;
        result = d->process_event(event);
    }

    return result ? Gtk::EventSequenceState::CLAIMED : Gtk::EventSequenceState::NONE;
}

Gtk::EventSequenceState Canvas::on_button_released(Gtk::GestureClick const &controller, int /\*n_press\* /, double x,
                                                   double y, int button)
{
    _state = (int)controller.get_current_event_state();
    d->last_mouse = Geom::Point(x, y);
    d->unreleased_presses &= ~(1 << button);

    // Drag the split view controller.
    if (_split_mode == SplitMode::SPLIT && _split_dragging) {
        _split_dragging = false;

        // Check if we are near the edge. If so, revert to normal mode.
        if (x < 5                                 ||
            y < 5                                 ||
            x > get_allocation().get_width()  - 5 ||
            y > get_allocation().get_height() - 5)
        {
            // Reset everything.
            update_cursor();
            set_split_mode(SplitMode::NORMAL);

            // Update action (turn into utility function?).
            auto window = dynamic_cast<Gtk::ApplicationWindow*>(get_root());
            if (!window) {
                std::cerr << "Canvas::on_motion_notify_event: window missing!" << std::endl;
                return Gtk::EventSequenceState::CLAIMED;
            }

            auto action = window->lookup_action("canvas-split-mode");
            if (!action) {
                std::cerr << "Canvas::on_motion_notify_event: action 'canvas-split-mode' missing!" << std::endl;
                return Gtk::EventSequenceState::CLAIMED;
            }

            auto saction = std::dynamic_pointer_cast<Gio::SimpleAction>(action);
            if (!saction) {
                std::cerr << "Canvas::on_motion_notify_event: action 'canvas-split-mode' not SimpleAction!" <<
std::endl; return Gtk::EventSequenceState::CLAIMED;
            }

            saction->change_state(static_cast<int>(SplitMode::NORMAL));
        }
    }

    if (button == 1) {
        d->autoscroll_end();
    }

    auto event = ButtonReleaseEvent();
    event.modifiers = _state;
    event.device = controller.get_current_event_device();
    event.orig_pos = *d->last_mouse;
    event.button = button;
    event.time = controller.get_current_event_time();

    auto result = d->process_event(event) ? Gtk::EventSequenceState::CLAIMED : Gtk::EventSequenceState::NONE;

    if (d->unreleased_presses == 0 && d->delayed_leave_event) {
        d->last_mouse = {};
        d->delayed_leave_event = false;

        auto event = LeaveEvent();
        event.modifiers = _state;

        d->process_event(event);
    }

    return result;
}

void Canvas::on_enter(Gtk::EventControllerMotion const &controller, double x, double y)
{
    if (d->delayed_leave_event) {
        d->delayed_leave_event = false;
        return;
    }

    _state = (int)controller.get_current_event_state();
    d->last_mouse = Geom::Point(x, y);

    auto event = EnterEvent();
    event.modifiers = _state;
    event.pos = *d->last_mouse;

    d->process_event(event);
}

void Canvas::on_leave(Gtk::EventControllerMotion const &controller)
{
    if (d->unreleased_presses != 0) {
        d->delayed_leave_event = true;
        return;
    }

    _state = (int)controller.get_current_event_state();
    d->last_mouse = {};

    auto event = LeaveEvent();
    event.modifiers = _state;

    d->process_event(event);
}
GTK-specific end */

void Canvas::on_focus_in() {
    /* GTK-specific start
    grab_focus(); // Why? Is this even needed anymore?
    GTK-specific end */
    _signal_focus_in.emit();
}

void Canvas::on_focus_out() {
    _signal_focus_out.emit();
}

/* QT-specific start */
// Qt: Event handlers called from Qt event() method
bool Canvas::on_scroll(double dx, double dy) {
    _state = static_cast<int>(QGuiApplication::keyboardModifiers());

    auto event = ScrollEvent();
    event.modifiers = _state;
    event.device = nullptr;
    event.delta = {dx, dy};
    // Qt: unit has default value PIXEL in struct
    // Qt: extinput not available from QWheelEvent, use defaults
    event.extinput = {};

    return d->process_event(event);
}

void Canvas::wheelEvent(QWheelEvent* event) {
    // Convert QWheelEvent to scroll delta
    QPointF pixelDelta = event->pixelDelta();
    QPoint angleDelta = event->angleDelta();
    double dx = 0.0;
    double dy = 0.0;

    // Prefer pixel delta if available, otherwise convert angle delta
    if (!pixelDelta.isNull()) {
        dx = -pixelDelta.x() / 10.0;
        dy = -pixelDelta.y() / 10.0;
    } else {
        // Standard wheel: 15 degrees per step, 120 units per step
        dx = angleDelta.x() / 120.0 * 15.0;
        dy = angleDelta.y() / 120.0 * 15.0;
    }

    if (on_scroll(dx, dy)) {
        event->accept();
    } else {
        // Event not handled, pass to parent
        parent_type::wheelEvent(event);
    }
}

void Canvas::on_button_pressed(ButtonPressEvent& event, int n_press) {
    _state = event.modifiers;
    d->last_mouse = event.orig_pos;
    d->unreleased_presses |= 1 << event.button;

    if (event.button == 3) {
        // Qt: TODO - handle shift modifier for sticky
    }

    // Drag the split view controller.
    if (_split_mode == SplitMode::SPLIT && _hover_direction != SplitDirection::NONE) {
        if (n_press == 1) {
            _split_dragging = true;
            _split_drag_start = Geom::IntPoint(event.orig_pos.x(), event.orig_pos.y());
            return;
        } else if (n_press == 2) {
            _split_direction = _hover_direction;
            _split_dragging = false;
            queue_draw();
            return;
        }
    }

    event.num_press = 1;
    d->process_event(event);

    if (n_press > 1) {
        event.num_press = n_press;
        d->process_event(event);
    }
}

void Canvas::on_button_released(ButtonReleaseEvent& event) {
    _state = event.modifiers;
    d->last_mouse = event.orig_pos;
    d->unreleased_presses &= ~(1 << event.button);

    // Drag the split view controller.
    if (_split_mode == SplitMode::SPLIT && _split_dragging) {
        _split_dragging = false;

        // Check if we are near the edge. If so, revert to normal mode.
        // Qt: TODO - implement get_allocation equivalent or use canvas dimensions
        if (event.orig_pos.x() < 5 || event.orig_pos.y() < 5 || event.orig_pos.x() > get_width() - 5 ||
            event.orig_pos.y() > get_height() - 5) {
            // Reset everything.
            update_cursor();
            set_split_mode(SplitMode::NORMAL);
            // Qt: TODO - update action state
        }
    }

    if (event.button == 1) {
        d->autoscroll_end();
    }

    d->process_event(event);

    if (d->unreleased_presses == 0 && d->delayed_leave_event) {
        d->last_mouse = {};
        d->delayed_leave_event = false;

        auto leaveEvent = LeaveEvent();
        leaveEvent.modifiers = _state;

        d->process_event(leaveEvent);
    }
}

void Canvas::on_enter(double x, double y, int state) {
    if (d->delayed_leave_event) {
        d->delayed_leave_event = false;
        return;
    }

    _state = state;
    d->last_mouse = Geom::Point(x, y);

    auto event = EnterEvent();
    event.modifiers = _state;
    event.pos = *d->last_mouse;

    d->process_event(event);
}

void Canvas::on_leave(int state) {
    if (d->unreleased_presses != 0) {
        d->delayed_leave_event = true;
        return;
    }

    _state = state;
    d->last_mouse = {};

    if (on_mouse_left) {
        on_mouse_left();
    }

    auto event = LeaveEvent();
    event.modifiers = _state;

    d->process_event(event);
}

void Canvas::mousePressEvent(QMouseEvent* event) {
    auto canvasEvent = Linea::convertMousePress(event, this);

    // Qt delivers double-clicks to mousePressEvent as a separate event type
    // (when mouseDoubleClickEvent is not overridden). Mirror GTK's GestureClick
    // n_press counter so tools can detect multi-clicks.
    int n_press = (event->type() == QEvent::MouseButtonDblClick) ? 2 : 1;

    on_button_pressed(*canvasEvent, n_press);
    event->accept();

    setFocus();
}

void Canvas::tabletEvent(QTabletEvent* event) {
    switch (event->type()) {
        case QEvent::TabletPress: {
            auto canvasEvent = Linea::convertTabletPress(event, this);
            on_button_pressed(*canvasEvent, 1);
            setFocus();
            break;
        }
        case QEvent::TabletMove: {
            auto canvasEvent = Linea::convertTabletMotion(event, this);
            on_motion(*canvasEvent);
            break;
        }
        case QEvent::TabletRelease: {
            auto canvasEvent = Linea::convertTabletRelease(event, this);
            on_button_released(*canvasEvent);
            break;
        }
        default:
            event->ignore();
            return;
    }
    event->accept();
}

void Canvas::mouseReleaseEvent(QMouseEvent* event) {
    auto canvasEvent = Linea::convertMouseRelease(event, this);

    on_button_released(*canvasEvent);
    event->accept();
}

void Canvas::mouseMoveEvent(QMouseEvent* event) {
    auto canvasEvent = Linea::convertMotion(event, this);
    on_motion(*canvasEvent);
    event->accept();
}

void Canvas::setIMCursorRect(QRect rect) {
    _im_cursor_rect = rect;
    QGuiApplication::inputMethod()->update(Qt::ImCursorRectangle);
}

void Canvas::resetIM() {
    QGuiApplication::inputMethod()->reset();
}

QVariant Canvas::inputMethodQuery(Qt::InputMethodQuery query) const {
    if (query == Qt::ImCursorRectangle) {
        return _im_cursor_rect;
    }
    return parent_type::inputMethodQuery(query);
}

void Canvas::inputMethodEvent(QInputMethodEvent* event) {
    if (!event->commitString().isEmpty()) {
        _signal_im_commit.emit(event->commitString());
    }
    event->accept();
}

bool Canvas::event(QEvent* event) {
    switch (event->type()) {
        case QEvent::ShortcutOverride: {
            // If the active tool wants all key input (e.g. text tool with cursor
            // placed), claim this key so Qt's shortcut map backs off and delivers
            // it as a normal keyPressEvent instead.
            if (_desktop) {
                if (auto tool = _desktop->getInputTool(); tool && tool->wantsAllKeys()) {
                    auto ke = dynamic_cast<QKeyEvent*>(event);
                    // Only claim keys that produce text or are navigation — not
                    // modifier-only presses which don't generate characters.
                    if (Linea::isTextInputKey(ke)) {
                        event->accept();
                        return true;
                    }
                }
            }
            return parent_type::event(event);
        }
        case QEvent::NativeGesture: {
            auto gestureEvent = static_cast<QNativeGestureEvent*>(event);
            if (gestureEvent->gestureType() == Qt::ZoomNativeGesture) {
                double value = gestureEvent->value();
                // Formula: item.scale = item.scale * (1 + event.value)
                double scale = 1.0 + value;
                if (_desktop) {
                    _desktop->on_zoom_scale(scale);
                }
                event->accept();
                return true;
            }
            return parent_type::event(event);
        }
        case QEvent::Enter: {
            if (!d->active) return true;
            auto enterEvent = static_cast<QEnterEvent*>(event);
            on_enter(enterEvent->position().x(), enterEvent->position().y(), _state);
            return true;
        }
        case QEvent::Leave:
            if (!d->active) return true;
            on_leave(_state);
            return true;
        default:
            return parent_type::event(event);
    }
}

bool Canvas::focusNextPrevChild(bool next) {
    // skip default widget handling to have 'tab' key delivered;
    // we cycle thru objects with 'tab' key instead
    return false;
}

/* GTK-specific start
bool Canvas::on_key_pressed(Gtk::EventControllerKey &controller, unsigned keyval, unsigned keycode,
                            Gdk::ModifierType state)
{
    _state = static_cast<int>(state);

    if (keyval == INK_KEY_VoidSymbol) return false;

    auto event = KeyPressEvent();
    event.modifiers = _state;
    event.device = controller.get_current_event_device();
    event.keyval = keyval;
    event.keycode = keycode;
    event.group = controller.get_group();
    event.time = controller.get_current_event_time();
    event.orig_pos = d->last_mouse;
    event.original = controller.get_current_event();

    return d->process_event(event);
}

void Canvas::on_key_released(Gtk::EventControllerKey &controller, unsigned keyval, unsigned keycode,
                             Gdk::ModifierType state)
{
    _state = static_cast<int>(state);

    auto event = KeyReleaseEvent();
    event.modifiers = _state;
    event.device = controller.get_current_event_device();
    event.keyval = keyval;
    event.keycode = keycode;
    event.group = controller.get_group();
    event.time = controller.get_current_event_time();
    event.orig_pos = d->last_mouse;
    event.original = controller.get_current_event();

    d->process_event(event);
}

void Canvas::on_key_released(int keyval, int keycode, int state)
{
    _state = static_cast<int>(state);

    auto event = KeyReleaseEvent();
    event.modifiers = _state;
    // Qt: device info not available from event controller, use defaults
    event.device = nullptr;
    event.keyval = keyval;
    event.keycode = keycode;
    event.group = 0;
    event.time = 0;
    event.orig_pos = d->last_mouse;
    event.original = nullptr;

    d->process_event(event);
}
 GTK-specific end */

void Canvas::keyPressEvent(QKeyEvent* event) {
    auto canvasEvent = Linea::convertKeyPress(event);

    _state = canvasEvent->modifiers;
    canvasEvent->orig_pos = d->last_mouse;
    if (!d->process_event(*canvasEvent)) {
        // Event not handled, pass to parent
        parent_type::keyPressEvent(event);
    }
}

void Canvas::keyReleaseEvent(QKeyEvent* event) {
    auto canvasEvent = Linea::convertKeyRelease(event);

    _state = canvasEvent->modifiers;
    canvasEvent->orig_pos = d->last_mouse;
    if (!d->process_event(*canvasEvent)) {
        // Event not handled, pass to parent
        parent_type::keyReleaseEvent(event);
    }
}
/* QT-specific end */

/* GTK-specific start
void Canvas::on_motion(Gtk::EventControllerMotion const &controller, double x, double y)
{
    auto const mouse = Geom::Point{x, y};
    if (mouse == d->last_mouse) {
        return; // Scrolling produces spurious motion events; discard them.
    }
    d->last_mouse = mouse;

    _state = (int)controller.get_current_event_state();

    // Handle interactions with the split view controller.
    if (_split_mode == SplitMode::XRAY) {
        queue_draw();
    } else if (_split_mode == SplitMode::SPLIT) {
        auto cursor_position = mouse.floor();

        // Move controller.
        if (_split_dragging) {
            auto delta = cursor_position - _split_drag_start;
            if (_hover_direction == SplitDirection::HORIZONTAL) {
                delta.x() = 0;
            } else if (_hover_direction == SplitDirection::VERTICAL) {
                delta.y() = 0;
            }
            _split_frac += Geom::Point(delta) / get_dimensions();
            _split_drag_start = cursor_position;
            queue_draw();
            return;
        }

        auto split_position = (_split_frac * get_dimensions()).round();
        auto diff = cursor_position - split_position;
        auto hover_direction = SplitDirection::NONE;
        if (Geom::Point(diff).length() < 20.0) {
            // We're hovering over circle, figure out which direction we are in.
            if (diff.y() - diff.x() > 0) {
                if (diff.y() + diff.x() > 0) {
                    hover_direction = SplitDirection::SOUTH;
                } else {
                    hover_direction = SplitDirection::WEST;
                }
            } else {
                if (diff.y() + diff.x() > 0) {
                    hover_direction = SplitDirection::EAST;
                } else {
                    hover_direction = SplitDirection::NORTH;
                }
            }
        } else if (_split_direction == SplitDirection::NORTH ||
                   _split_direction == SplitDirection::SOUTH)
        {
            if (std::abs(diff.y()) < 3) {
                // We're hovering over the horizontal line.
                hover_direction = SplitDirection::HORIZONTAL;
            }
        } else {
            if (std::abs(diff.x()) < 3) {
                // We're hovering over the vertical line.
                hover_direction = SplitDirection::VERTICAL;
            }
        }

        if (_hover_direction != hover_direction) {
            _hover_direction = hover_direction;
            update_cursor();
            queue_draw();
        }

        if (_hover_direction != SplitDirection::NONE) {
            // We're hovering, don't pick or emit event.
            return;
        }
    }

    // Avoid embarrassing neverending autoscroll in case the button-released handler somehow doesn't fire.
    if (!(_state & (INK_BUTTON1_MASK | INK_BUTTON2_MASK | INK_BUTTON3_MASK))) {
        d->autoscroll_end();
    }

    auto gdkevent = controller.get_current_event();

    auto event = MotionEvent();
    event.modifiers = _state;
    event.device = controller.get_current_event_device();
    event.pos = *d->last_mouse;
    event.time = controller.get_current_event_time();
    event.extinput = extinput_from_gdkevent(*gdkevent);
    event.history = finemotionhistory_from_gdkevent(*gdkevent);

    auto hist_transform = get_event_transform(gdkevent->get_surface(), *this);
    hist_transform *= Geom::Translate{_pos};
    if (d->stores.mode() == Stores::Mode::Decoupled) {
        hist_transform *= _affine.inverse() * d->canvasitem_ctx->affine();
    }

    for (auto &hist : event.history) {
        hist.pos *= hist_transform;
    }

    d->process_event(event);
}
GTK-specific end */

/* QT-specific start */
void Canvas::on_motion(MotionEvent& event) {
    _state = event.modifiers;

    const auto mouse = event.pos;
    if (mouse == d->last_mouse) {
        return; // Discard spurious motion events
    }
    d->last_mouse = mouse;

    if (on_mouse_moved) {
        on_mouse_moved(QPointF(mouse.x(), mouse.y()));
    }

    // Handle interactions with the split view controller
    if (_split_mode == SplitMode::XRAY) {
        queue_draw();
    } else if (_split_mode == SplitMode::SPLIT) {
        auto cursor_position = mouse.floor();

        // Move controller
        if (_split_dragging) {
            auto delta = cursor_position - _split_drag_start;
            if (_hover_direction == SplitDirection::HORIZONTAL) {
                delta.x() = 0;
            } else if (_hover_direction == SplitDirection::VERTICAL) {
                delta.y() = 0;
            }
            _split_frac += Geom::Point(delta) / get_dimensions();
            _split_drag_start = cursor_position;
            queue_draw();
            return;
        }

        auto split_position = (_split_frac * get_dimensions()).round();
        auto diff = cursor_position - split_position;
        auto hover_direction = SplitDirection::NONE;
        if (Geom::Point(diff).length() < 20.0) {
            // We're hovering over circle, figure out which direction we are in
            if (diff.y() - diff.x() > 0) {
                if (diff.y() + diff.x() > 0) {
                    hover_direction = SplitDirection::SOUTH;
                } else {
                    hover_direction = SplitDirection::WEST;
                }
            } else {
                if (diff.y() + diff.x() > 0) {
                    hover_direction = SplitDirection::EAST;
                } else {
                    hover_direction = SplitDirection::NORTH;
                }
            }
        } else if (_split_direction == SplitDirection::NORTH || _split_direction == SplitDirection::SOUTH) {
            if (std::abs(diff.y()) < 3) {
                // We're hovering over the horizontal line
                hover_direction = SplitDirection::HORIZONTAL;
            }
        } else {
            if (std::abs(diff.x()) < 3) {
                // We're hovering over the vertical line
                hover_direction = SplitDirection::VERTICAL;
            }
        }

        if (_hover_direction != hover_direction) {
            _hover_direction = hover_direction;
            update_cursor();
            queue_draw();
        }

        if (_hover_direction != SplitDirection::NONE) {
            // We're hovering, don't pick or emit event
            return;
        }
    }

    // Avoid embarrassing neverending autoscroll in case the button-released handler somehow doesn't fire
    if (!(_state & (0x1 | 0x2 | 0x4))) { // Qt::LeftButton | Qt::RightButton | Qt::MiddleButton masks
        d->autoscroll_end();
    }

    d->process_event(event);
}
/* QT-specific end */

/**
 * Unified handler for all events.
 * @param event Event to process
 * @return True if event was handled
 */
bool CanvasPrivate::process_event(CanvasEvent& event) {
    framecheck_whole_function(this)

        if (!active) {
        std::cerr << "Canvas::process_event: Called while not active!" << std::endl;
        return false;
    }

    // Do event-specific processing.
    switch (event.type()) {
        case EventType::SCROLL: {
            // Save the current event-receiving item just before scrolling starts. It will continue to receive scroll
            // events until the mouse is moved.
            if (!pre_scroll_grabbed_item) {
                pre_scroll_grabbed_item = q->_current_canvas_item;
                if (q->_grabbed_canvas_item && !q->_current_canvas_item->is_descendant_of(q->_grabbed_canvas_item)) {
                    pre_scroll_grabbed_item = q->_grabbed_canvas_item;
                }
            }

            // Process the scroll event...
            bool retval = emit_event(event);

            // ...then repick.
            repick();

            return retval;
        }

        case EventType::BUTTON_PRESS: {
            pre_scroll_grabbed_item = nullptr;

            // Pick the current item as if the button were not pressed...
            repick();

            // ...then process the event after the button has been pressed.
            q->_state = event.modifiersAfter();
            return emit_event(event);
        }

        case EventType::BUTTON_RELEASE: {
            pre_scroll_grabbed_item = nullptr;

            // Process the event as if the button were pressed...
            bool retval = emit_event(event);

            // ...then repick after the button has been released.
            q->_state = event.modifiersAfter();
            repick();

            return retval;
        }

        case EventType::ENTER:
            pre_scroll_grabbed_item = nullptr;
            return repick();

        case EventType::LEAVE:
            pre_scroll_grabbed_item = nullptr;
            // This is needed to remove alignment or distribution snap indicators.
            if (q->_desktop) {
                q->_desktop->getSnapIndicator()->remove_snaptarget();
            }
            return repick();

        case EventType::KEY_PRESS:
        case EventType::KEY_RELEASE:
            return emit_event(event);

        case EventType::MOTION:
            pre_scroll_grabbed_item = nullptr;
            repick();
            return emit_event(event);

        default:
            return false;
    }
}

/**
 * Internal helper method to retrieve the canvas item under the given
 * point, taking into account the current render mode and other
 * characteristics.
 *
 * @param pt The point in window coordinates
 * @return The canvas item under the point, or nullptr
 */
CanvasItem* CanvasPrivate::find_item_at(Geom::Point pt) {
    // Look at where the cursor is to see if one should pick with outline mode.
    bool outline = q->canvas_point_in_outline_zone(pt);

    // Convert to world coordinates.
    pt += q->_pos;
    if (stores.mode() == Stores::Mode::Decoupled) {
        pt *= q->_affine.inverse() * canvasitem_ctx->affine();
    }

    if (!q->_drawing) {
        return nullptr;
    }

    if (auto desktop = q->get_desktop()) {
        if (auto cid = desktop->getCanvasDrawing()) {
            cid->set_pick_outline(outline);
        }
    }
    auto result = canvasitem_ctx->root()->pick_item(pt);
    return result;
}

/**
 * This function is called by 'process_event' to manipulate the state variables relating
 * to the current object under the mouse. Additionally, it will generate enter and leave events
 * for canvas items if the current item changes.
 *
 * This routine reacts to events from the canvas. Its main purpose is to find the canvas item
 * closest to the cursor where the event occurred and synthesise enter and leave events for the
 * current and previously selected items.
 *
 * The coordinates and state used for picking is set by the various event handlers and used
 * here. This routine may be called any number of times for the same event. This is useful for
 * cases in which re-picking is necessary but the cursor position has not changed (e.g. scrolling).
 *
 * @return True if the enter or leave event was handled
 */
bool CanvasPrivate::repick() {
    // Ensure requested geometry updates are performed first.
    ensure_geometry_uptodate();

    bool button_down = false;
    if (!q->_all_enter_events) {
        // Only set true in connector-tool.cpp.

        // If a button is down, we'll perform enter and leave events on the
        // current item, but not enter on any other item. This is more or
        // less like X pointer grabbing for canvas items.
        /* GTK-specific start
        button_down = q->_state & (INK_BUTTON1_MASK |
                                   INK_BUTTON2_MASK |
                                   INK_BUTTON3_MASK |
                                   INK_BUTTON4_MASK |
                                   INK_BUTTON5_MASK);
        GTK-specific end */
        /* QT-specific start */
        // Qt: Check button state from the converted event state.
        button_down =
            q->_state & (INK_BUTTON1_MASK | INK_BUTTON2_MASK | INK_BUTTON3_MASK | INK_BUTTON4_MASK | INK_BUTTON5_MASK);
        /* QT-specific end */
        if (!button_down) {
            q->_left_grabbed_item = false;
        }
    }

    // Find new item
    q->_current_canvas_item_new = nullptr;

    // An empty last_mouse means there is no new item (i.e. cursor has left the canvas).
    if (last_mouse && canvasitem_ctx->root()->is_visible()) {
        q->_current_canvas_item_new = find_item_at(*last_mouse);
    }

    if (q->_current_canvas_item_new == q->_current_canvas_item && !q->_left_grabbed_item) {
        // Current item did not change!
        return false;
    }

    // Synthesize events for old and new current items.
    bool retval = false;
    if (q->_current_canvas_item_new != q->_current_canvas_item && q->_current_canvas_item && !q->_left_grabbed_item) {
        auto event = LeaveEvent();
        event.modifiers = q->_state;
        retval = emit_event(event);
    }

    if (!q->_all_enter_events) {
        // new_current_item may have been set to nullptr during the call to emitEvent() above.
        if (q->_current_canvas_item_new != q->_current_canvas_item && button_down) {
            q->_left_grabbed_item = true;
            return retval;
        }
    }

    // Handle the rest of cases
    q->_left_grabbed_item = false;
    q->_current_canvas_item = q->_current_canvas_item_new;

    if (q->_current_canvas_item) {
        auto event = EnterEvent();
        event.modifiers = q->_state;
        event.pos = *last_mouse; // nonempty by if condition
        retval = emit_event(event);
    }

    return retval;
}

/**
 * Fires an event at the canvas, after a little pre-processing. The event then bubbles up the
 * CanvasItem tree until an object or tool handles it.
 *
 * If the event is not handled, the method returns false and the event is passed back to GTK where
 * it propagates back up the widget tree in the 'bubble' propagation phase.
 *
 * Canvas items register their interest by connecting to the "event" signal.
 *
 * Example in desktop.cpp:
 *     canvas_catchall->connect_event(sigc::bind(sigc::ptr_fun(sp_desktop_root_handler), this));
 *
 * @param event Event to dispatch to the canvas
 * @return Returns true if handled.
 */
bool CanvasPrivate::emit_event(CanvasEvent& event) {
    ensure_geometry_uptodate();

    // While an overlay tool is set it owns all canvas input, regardless of grabs.
    const bool overlay = q->_desktop && q->_desktop->getOverlayTool();

    // Handle grabbed items.
    if (!overlay && q->_grabbed_canvas_item && !(event.type() & q->_grabbed_event_mask)) {
        return false;
    }

    // Convert to world coordinates.
    auto conv = [&, this](Geom::Point& p) {
        p += q->_pos;
        if (stores.mode() == Stores::Mode::Decoupled) {
            p = p * q->_affine.inverse() * canvasitem_ctx->affine();
        }
    };

    inspect_event(
        event, [&](EnterEvent& event) { conv(event.pos); }, [&](MotionEvent& event) { conv(event.pos); },
        [&](ButtonEvent& event) {
            event.pos = event.orig_pos;
            conv(event.pos);
        },
        [&](KeyEvent& event) {
            event.pos = event.orig_pos;
            if (event.pos) {
                conv(*event.pos);
            }
        },
        [&](CanvasEvent& event) {});

    // Block undo/redo while anything is dragged.
    inspect_event(
        event,
        [&](ButtonPressEvent& event) {
            if (event.button == 1) {
                q->_is_dragging = true;
            }
        },
        [&](ButtonReleaseEvent& event) { q->_is_dragging = false; }, [&](CanvasEvent& event) {});

    if (overlay) {
        return q->_desktop->handleOverlayEvent(event);
    }

    if (q->_current_canvas_item) {
        // Choose where to send event.
        auto item = q->_current_canvas_item;

        if (q->_grabbed_canvas_item && !q->_current_canvas_item->is_descendant_of(q->_grabbed_canvas_item)) {
            item = q->_grabbed_canvas_item;
        }

        if (pre_scroll_grabbed_item && event.type() == EventType::SCROLL) {
            item = pre_scroll_grabbed_item;
        }

        // Propagate the event up the canvas item hierarchy until handled.
        while (item) {
            if (item->handle_event(event)) return true;
            item = item->get_parent();
        }
    } else if (q->_desktop && (event.type() == EventType::KEY_PRESS || event.type() == EventType::KEY_RELEASE)) {
        // Pass keyboard events back to the desktop root handler so TextTool can work
        return sp_desktop_root_handler(event, q->_desktop);
    }

    return false;
}

void CanvasPrivate::ensure_geometry_uptodate() {
    if (q->_need_update && !q->_drawing->snapshotted() && !canvasitem_ctx->snapshotted()) {
        FrameCheck::Event fc;
        if (prefs.debug_framecheck) fc = FrameCheck::Event("update", 1);
        q->_need_update = false;
        canvasitem_ctx->root()->update(false);
    }
}

/*
 * Protected functions
 */

Geom::IntPoint Canvas::get_dimensions() const {
    return {get_width(), get_height()};
}

/**
 * Is world point inside canvas area?
 */
bool Canvas::world_point_inside_canvas(const Geom::Point& world) const {
    return get_area_world().contains(world.floor());
}

/**
 * Translate point in canvas to world coordinates.
 */
Geom::Point Canvas::canvas_to_world(const Geom::Point& point) const {
    return point + _pos;
}

/**
 * Return the area shown in the canvas in world coordinates.
 */
Geom::IntRect Canvas::get_area_world() const {
    return Geom::IntRect(_pos, _pos + get_dimensions());
    // auto dim = get_dimensions();
    // return Geom::IntRect(_pos.x(), _pos.y(), _pos.x() + dim.x(), _pos.y() + dim.y());
}

/**
 * Return whether a point in screen space / canvas coordinates is inside the region
 * of the canvas where things respond to mouse clicks as if they are in outline mode.
 */
bool Canvas::canvas_point_in_outline_zone(const Geom::Point& p) const {
    if (_render_mode == RenderMode::OUTLINE || _render_mode == RenderMode::OUTLINE_OVERLAY) {
        return true;
    } else if (_split_mode == SplitMode::SPLIT) {
        auto split_position = _split_frac * get_dimensions();
        switch (_split_direction) {
            case SplitDirection::NORTH:
                return p.y() > split_position.y();
            case SplitDirection::SOUTH:
                return p.y() < split_position.y();
            case SplitDirection::WEST:
                return p.x() > split_position.x();
            case SplitDirection::EAST:
                return p.x() < split_position.x();
            default:
                return false;
        }
    } else {
        return false;
    }
}

/**
 * Return the last known mouse position of center if off-canvas.
 */
std::optional<Geom::Point> Canvas::get_last_mouse() const {
    return d->last_mouse;
}

const Geom::Affine& Canvas::get_geom_affine() const {
    return d->canvasitem_ctx->affine();
}

void CanvasPrivate::queue_draw_area(const Geom::IntRect& rect) {
    q->queue_draw();
    // Todo: Use the following if/when gtk supports partial invalidations again.
    // q->queue_draw_area(rect.left(), rect.top(), rect.width(), rect.height());
}

/**
 * Invalidate drawing and redraw during idle.
 */
void Canvas::redraw_all() {
    if (!d->active) {
        // CanvasItems redraw their area when being deleted... which happens when the Canvas is destroyed.
        // We need to ignore their requests!
        return;
    }
    d->invalidated->do_union(geom_to_cairo(d->stores.store().rect));
    d->schedule_redraw();
    if (d->prefs.debug_show_unclean) queue_draw();
}

/**
 * Redraw the given area during idle.
 */
void Canvas::redraw_area(int x0, int y0, int x1, int y1) {
    if (!d->active) {
        // CanvasItems redraw their area when being deleted... which happens when the Canvas is destroyed.
        // We need to ignore their requests!
        return;
    }

    // Clamp area to Cairo's technically supported max size (-2^30..+2^30-1).
    // This ensures that the rectangle dimensions don't overflow and wrap around.
    constexpr int min_coord = -(1 << 30);
    constexpr int max_coord = (1 << 30) - 1;

    x0 = std::clamp(x0, min_coord, max_coord);
    y0 = std::clamp(y0, min_coord, max_coord);
    x1 = std::clamp(x1, min_coord, max_coord);
    y1 = std::clamp(y1, min_coord, max_coord);

    if (x0 >= x1 || y0 >= y1) {
        return;
    }

    if (d->redraw_active && d->invalidated->empty()) {
        d->abort_flags.store((int)AbortFlags::Soft, std::memory_order_relaxed); // responding to partial invalidations
                                                                                // takes priority over prerendering
        if (d->prefs.debug_logging) std::cout << "Soft exit request" << std::endl;
    }

    const auto rect = Geom::IntRect(x0, y0, x1, y1);
    d->invalidated->do_union(geom_to_cairo(rect));
    d->schedule_redraw();
    if (d->prefs.debug_show_unclean) queue_draw();
}

void Canvas::redraw_area(Geom::Coord x0, Geom::Coord y0, Geom::Coord x1, Geom::Coord y1) {
    // Handle overflow during conversion gracefully.
    // Round outward to make sure integral coordinates cover the entire area.
    constexpr Geom::Coord min_int = std::numeric_limits<int>::min();
    constexpr Geom::Coord max_int = std::numeric_limits<int>::max();

    redraw_area((int)std::floor(std::clamp(x0, min_int, max_int)), (int)std::floor(std::clamp(y0, min_int, max_int)),
                (int)std::ceil(std::clamp(x1, min_int, max_int)), (int)std::ceil(std::clamp(y1, min_int, max_int)));
}

void Canvas::redraw_area(const Geom::Rect& area) {
    redraw_area(area.left(), area.top(), area.right(), area.bottom());
}

/**
 * Redraw after changing canvas item geometry.
 */
void Canvas::request_update() {
    // Flag geometry as needing update.
    _need_update = true;

    // Trigger the redraw process to perform the update.
    d->schedule_redraw();
}

/**
 * Scroll window so drawing point 'pos' is at upper left corner of canvas.
 */
void Canvas::set_pos(const Geom::IntPoint& pos) {
    if (pos == _pos) {
        return;
    }

    _pos = pos;

    d->schedule_redraw();
    queue_draw();
}

/**
 * Set the affine for the canvas.
 */
void Canvas::set_affine(const Geom::Affine& affine) {
    if (_affine == affine) {
        return;
    }

    _affine = affine;

    request_update();
    // d->schedule_redraw();
    queue_draw();
}

/**
 * Set the desk colour. Transparency is interpreted as amount of checkerboard.
 */
void Canvas::set_desk(uint32_t rgba) {
    if (d->desk == rgba) return;
    bool invalidated = d->background_in_stores_enabled;
    d->desk = rgba;
    invalidated |= d->background_in_stores_enabled = d->background_in_stores_required();
    if (get_realized() && invalidated) redraw_all();
    queue_draw();
}

void Canvas::set_shadow(uint32_t rgba, float size) {
    if (d->shadow == rgba) {
        return;
    }
    d->shadow = rgba;
    d->shadow_width = size;
    if (get_realized() && get_opengl_enabled()) queue_draw();
}

/**
 * Set the page colour. Like the desk colour, transparency is interpreted as checkerboard.
 */
void Canvas::set_page(uint32_t rgba) {
    if (d->page == rgba) return;
    bool invalidated = d->background_in_stores_enabled;
    d->page = rgba;
    invalidated |= d->background_in_stores_enabled = d->background_in_stores_required();
    if (get_realized() && invalidated) redraw_all();
    queue_draw();
}

void Canvas::set_render_mode(RenderMode mode) {
    if (mode == _render_mode) return;
    _render_mode = mode;
    d->schedule_redraw();
}

void Canvas::set_color_mode(ColorMode mode) {
    _color_mode = mode;
    if (_drawing) {
        _drawing->setColorMode(_color_mode);
    }
}

void Canvas::set_split_mode(SplitMode mode) {
    if (mode == _split_mode) return;
    _split_mode = mode;
    d->schedule_redraw();
    if (_split_mode == SplitMode::SPLIT) {
        _hover_direction = SplitDirection::NONE;
        _split_frac = {0.5, 0.5};
    }
}

void Canvas::set_antialiasing_enabled(bool enabled) {
    if (enabled != _antialiasing_enabled) {
        _antialiasing_enabled = enabled;
        _drawing->setAntialiasingOverride(get_antialiasing_override(_antialiasing_enabled));
    }
}

void Canvas::set_clip_to_page_mode(bool clip) {
    if (clip != d->clip_to_page) {
        d->clip_to_page = clip;
        d->schedule_redraw();
    }
}

/**
 * Clear current and grabbed items.
 */
void Canvas::canvas_item_destructed(CanvasItem* item) {
    // temp:
    if (!d) return;

    if (!d->active) {
        return;
    }

    if (item == _current_canvas_item) {
        _current_canvas_item = nullptr;
    }

    if (item == _current_canvas_item_new) {
        _current_canvas_item_new = nullptr;
    }

    if (item == _grabbed_canvas_item) {
        item->ungrab(); // Calls gtk_grab_remove(canvas).
    }

    if (item == d->pre_scroll_grabbed_item) {
        d->pre_scroll_grabbed_item = nullptr;
    }
}

std::optional<Geom::PathVector> CanvasPrivate::calc_page_clip() const {
    if (!clip_to_page) {
        return {};
    }

    Geom::PathVector pv;
    for (auto& rect : pi.pages) {
        pv.push_back(Geom::Path(rect));
    }
    return pv;
}

// Set the cms transform
void Canvas::set_cms_transform() {
    // TO DO: Select per monitor. Note Gtk has a bug where the monitor is not correctly reported on start-up.
    // auto display = get_display();
    // auto monitor = display->get_monitor_at_window(get_window());
    // std::cout << "  " << monitor->get_manufacturer() << ", " << monitor->get_model() << std::endl;

    // gtk4
    // auto surface = get_surface();
    // auto the_monitor = display->get_monitor_at_surface(surface);

    _cms_transform = Colors::CMS::System::get().getDisplayTransform();
}

// Change cursor
void Canvas::update_cursor() {
    if (!_desktop) {
        return;
    }

    switch (_hover_direction) {
        case SplitDirection::NONE:
            if (auto tool = _desktop->getInputTool()) {
                tool->use_tool_cursor();
            }
            break;

        case SplitDirection::NORTH:
        case SplitDirection::EAST:
        case SplitDirection::SOUTH:
        case SplitDirection::WEST: {
            set_cursor(Qt::PointingHandCursor);
            break;
        }

        case SplitDirection::HORIZONTAL: {
            set_cursor(Qt::SizeVerCursor);
            break;
        }

        case SplitDirection::VERTICAL: {
            set_cursor(Qt::SizeHorCursor);
            break;
        }

        default:
            // Shouldn't reach.
            std::cerr << "Canvas::update_cursor: Unknown hover direction!" << std::endl;
    }
}

/* GTK-specific start
void Canvas::size_allocate_vfunc(int const width, int const height, int const baseline)
{
    parent_type::size_allocate_vfunc(width, height, baseline);

    if (width == 0 || height == 0) {
        // Widget is being hidden, don't count it.
        return;
    }

    auto const new_dimensions = Geom::IntPoint{width, height};

    // Keep canvas centered and optionally zoomed in.
    if (_desktop && new_dimensions != d->old_dimensions && d->old_dimensions != Geom::IntPoint{0, 0}) {
        auto const midpoint = _desktop->w2d(_pos + Geom::Point(d->old_dimensions) * 0.5);
        double zoom = _desktop->current_zoom();

        auto prefs = Preferences::get();
        if (prefs->getBool("/options/stickyzoom/value", false)) {
            // Calculate adjusted zoom.
            auto const old_minextent = min(d->old_dimensions);
            auto const new_minextent = min(new_dimensions);
            if (old_minextent != 0) {
                zoom *= (double)new_minextent / old_minextent;
            }
        }

        _desktop->zoom_absolute(midpoint, zoom, false);
    }

    d->old_dimensions = new_dimensions;

    _signal_resize.emit();

    d->schedule_redraw(true);
}
GTK-specific end */
/* QT-specific start */
void Canvas::size_allocate(const int width, const int height) {
    // Qt: No parent call needed

    if (width == 0 || height == 0) {
        // Widget is being hidden, don't count it.
        return;
    }

    const auto new_dimensions = Geom::IntPoint{width, height};

    // Keep canvas centered and optionally zoomed in.
    if (_desktop && new_dimensions != d->old_dimensions && d->old_dimensions != Geom::IntPoint{0, 0}) {
        const auto midpoint = _desktop->w2d(_pos + Geom::Point(d->old_dimensions) * 0.5);
        double zoom = _desktop->current_zoom();

        auto prefs = Preferences::get();
        if (prefs->getBool("/options/stickyzoom/value", false)) {
            // Calculate adjusted zoom.
            const auto old_minextent = min(d->old_dimensions);
            const auto new_minextent = min(new_dimensions);
            if (old_minextent != 0) {
                zoom *= (double)new_minextent / old_minextent;
            }
        }

        _desktop->zoom_absolute(midpoint, zoom, false);
    }

    d->old_dimensions = new_dimensions;

    _signal_resize.emit();

    d->schedule_redraw(true);
}
/* QT-specific end */

/* QT-specific start */
void Canvas::resizeEvent(QResizeEvent* event) {
    parent_type::resizeEvent(event);
    size_allocate(event->size().width(), event->size().height());
}

QOpenGLContext* Canvas::create_context() {
    return context();
}

void Canvas::on_made_current() {
    // Qt has rebound its own framebuffer, so the pipeline state cached by the graphics backend is stale.
    if (d->graphics) {
        d->graphics->invalidated_glstate();
    }
}
/* QT-specific end */

/* GTK-specific start
Glib::RefPtr<Gdk::GLContext> Canvas::create_context()
{
    Glib::RefPtr<Gdk::GLContext> result;

    try {
        result = dynamic_cast<Gtk::Window &>(*get_root()).get_surface()->create_gl_context();
    } catch (const Gdk::GLError &e) {
        std::cerr << "Failed to create OpenGL context: " << e.what() << std::endl;
        return {};
    }

    result->set_allowed_apis(Gdk::GLApi::GL);

    try {
        result->realize();
    } catch (const Glib::Error &e) {
        std::cerr << "Failed to realize OpenGL context: " << e.what() << std::endl;
        return {};
    }
}
GTK-specific end */

/* QT-specific start */
// QOpenGLContext* Canvas::create_context()
// {
//     // Qt: OpenGL context managed by QOpenGLWindow
//     return QOpenGLContext::currentContext();
// }
/* QT-specific end */

/* GTK-specific start */
bool Canvas::paint_widget(const QOpenGLContext& context, Cairo::RefPtr<Cairo::Context>& ctx) {
    framecheck_whole_function(d)

        if (!d->active) {
        std::cerr << "Canvas::paint_widget: Called while not active!" << std::endl;
        return false;
    }

    if constexpr (false) d->canvasitem_ctx->root()->canvas_item_print_tree();

    // On activation, launch_redraw() is scheduled at a priority much higher than draw, so it
    // should have been called at least one before this point to perform vital initialisation
    // (needed not to crash). However, we don't want to rely on that, hence the following check.
    if (d->stores.mode() == Stores::Mode::None) {
        std::cerr << "Canvas::paint_widget: Called while active but uninitialised!" << std::endl;
        return false;
    }

    // If launch_redraw() has been scheduled but not yet called, call it now so there's no
    // possibility of it getting blocked indefinitely by a busy idle loop.
    /* GTK-specific start
    if (d->schedule_redraw_conn) {
        // Note: This also works around the bug https://gitlab.com/inkscape/inkscape/-/issues/4696.
        d->launch_redraw();
        d->schedule_redraw_conn.disconnect();
    }
    GTK-specific end */
    /* QT-specific start */
    if (d->schedule_redraw_queued) {
        d->schedule_redraw_queued = false;
        d->launch_redraw();
    }
    /* QT-specific end */

    // Commit pending tiles in case GTK called on_draw even though after_redraw() is scheduled at higher priority.
    d->commit_tiles();

    if (get_opengl_enabled()) {
        bind_framebuffer();
    }

    Graphics::PaintArgs args;
    args.mouse = d->last_mouse;
    args.render_mode = d->render_mode;
    args.splitmode = d->split_mode;
    args.splitfrac = _split_frac;
    args.splitdir = _split_direction;
    args.hoverdir = _hover_direction;
    args.yaxisdir = _desktop ? _desktop->yaxisdir() : 1.0;
    // Cairo::RefPtr<Cairo::ImageSurface> surface = Cairo::ImageSurface::create(Cairo::Surface::Format::ARGB32,
    // get_width(), get_height()); auto ctx = Cairo::Context::create(surface);
    d->graphics->paint_widget(Fragment{_affine, get_area_world()}, args, ctx);

    // If asked, run an animation loop.
    if (d->prefs.debug_animate) {
        auto t = g_get_monotonic_time() / 1700000.0;
        auto affine = Geom::Rotate(t * 5) * Geom::Scale(1.0 + 0.6 * cos(t * 2));
        set_affine(affine);
        auto dim = _desktop && _desktop->doc() ? _desktop->doc()->getDimensions() : Geom::Point();
        set_pos(Geom::Point((0.5 + 0.3 * cos(t * 2)) * dim.x(), (0.5 + 0.3 * sin(t * 3)) * dim.y()) * affine -
                Geom::Point(get_dimensions()) * 0.5);
    }

    return true;
}
/* */

/*
 * Async redrawing process
 */

// Replace a region with a larger region consisting of fewer, larger rectangles. (Allowed to slightly overlap.)
auto coarsen(const Cairo::RefPtr<Cairo::Region>& region, int min_size, int glue_size, double min_fullness) {
    // Sort the rects by minExtent.
    struct Compare {
        bool operator () (const Geom::IntRect& a, const Geom::IntRect& b) const {
            return a.minExtent() < b.minExtent();
        }
    };
    std::multiset<Geom::IntRect, Compare> rects;
    int nrects = region->get_num_rectangles();
    for (int i = 0; i < nrects; i++) {
        rects.emplace(cairo_to_geom(region->get_rectangle(i)));
    }

    // List of processed rectangles.
    std::vector<Geom::IntRect> processed;
    processed.reserve(nrects);

    // Removal lists.
    std::vector<decltype(rects)::iterator> remove_rects;
    std::vector<int> remove_processed;

    // Repeatedly expand small rectangles by absorbing their nearby small rectangles.
    while (!rects.empty() && rects.begin()->minExtent() < min_size) {
        // Extract the smallest unprocessed rectangle.
        auto rect = *rects.begin();
        rects.erase(rects.begin());

        // Initialise the effective glue size.
        int effective_glue_size = glue_size;

        while (true) {
            // Find the glue zone.
            auto glue_zone = rect;
            glue_zone.expandBy(effective_glue_size);

            // Absorb rectangles in the glue zone. We could do better algorithmically speaking, but in real life it's
            // already plenty fast.
            auto newrect = rect;
            int absorbed_area = 0;

            remove_rects.clear();
            for (auto it = rects.begin(); it != rects.end(); ++it) {
                if (glue_zone.contains(*it)) {
                    newrect.unionWith(*it);
                    absorbed_area += it->area();
                    remove_rects.emplace_back(it);
                }
            }

            remove_processed.clear();
            for (int i = 0; i < processed.size(); i++) {
                auto& r = processed[i];
                if (glue_zone.contains(r)) {
                    newrect.unionWith(r);
                    absorbed_area += r.area();
                    remove_processed.emplace_back(i);
                }
            }

            // If the result was too empty, try again with a smaller glue size.
            double fullness = (double)(rect.area() + absorbed_area) / newrect.area();
            if (fullness < min_fullness) {
                effective_glue_size /= 2;
                continue;
            }

            // Commit the change.
            rect = newrect;

            for (auto& it : remove_rects) {
                rects.erase(it);
            }

            for (int j = (int)remove_processed.size() - 1; j >= 0; j--) {
                int i = remove_processed[j];
                processed[i] = processed.back();
                processed.pop_back();
            }

            // Stop growing if not changed or now big enough.
            bool finished = absorbed_area == 0 || rect.minExtent() >= min_size;
            if (finished) {
                break;
            }

            // Otherwise, continue normally.
            effective_glue_size = glue_size;
        }

        // Put the finished rectangle in processed.
        processed.emplace_back(rect);
    }

    // Put any remaining rectangles in processed.
    for (auto& rect : rects) {
        processed.emplace_back(rect);
    }

    return processed;
}
/* GTK-specific end */

static std::optional<Geom::Dim2> bisect(const Geom::IntRect& rect, int tile_size) {
    int bw = rect.width();
    int bh = rect.height();

    // Chop in half along the bigger dimension if the bigger dimension is too big.
    if (bw > bh) {
        if (bw > tile_size) {
            return Geom::X;
        }
    } else {
        if (bh > tile_size) {
            return Geom::Y;
        }
    }

    return {};
}

void CanvasPrivate::init_tiler() {
    // Begin processing redraws.
    rd.start_time = g_get_monotonic_time();
    rd.phase = 0;
    rd.vis_store = (rd.visible & rd.store.rect).regularized();

    if (!init_redraw()) {
        sync.signalExit();
        return;
    }

    // Launch render threads to process tiles.
    rd.timeoutflag = false;

    rd.numactive = rd.numthreads;

    for (int i = 0; i < rd.numthreads - 1; i++) {
        boost::asio::post(*pool, [=, this] { render_tile(i); });
    }

    render_tile(rd.numthreads - 1);
}

bool CanvasPrivate::init_redraw() {
    assert(rd.rects.empty());

    switch (rd.phase) {
        case 0:
            if (rd.vis_store && rd.decoupled_mode) {
                // The highest priority to redraw is the region that is visible but not covered by either clean or
                // snapshot content, if in decoupled mode. If this is not rendered immediately, it will be perceived as
                // edge flicker, most noticeably on zooming out, but also on rotation too.
                process_redraw(*rd.vis_store, unioned(updater->clean_region->copy(), rd.snapshot_drawn));
                return true;
            } else {
                rd.phase++;
                // fallthrough
            }

        case 1:
            if (rd.vis_store) {
                // The main priority to redraw, and the bread and butter of Inkscape's painting, is the visible content
                // that is not clean. This may be done over several cycles, at the direction of the Updater, each
                // outwards from the mouse.
                process_redraw(*rd.vis_store, updater->get_next_clean_region());
                return true;
            } else {
                rd.phase++;
                // fallthrough
            }

        case 2: {
            // The lowest priority to redraw is the prerender margin around the visible rectangle.
            // (This is in addition to any opportunistic prerendering that may have already occurred in the above
            // steps.)
            auto prerender = expandedBy(rd.visible, rd.margin);
            auto prerender_store = (prerender & rd.store.rect).regularized();
            if (prerender_store) {
                process_redraw(*prerender_store, updater->clean_region);
                return true;
            } else {
                return false;
            }
        }

        default:
            assert(false);
            return false;
    }
}

// Paint a given subrectangle of the store given by 'bounds', but avoid painting the part of it within 'clean' if
// possible. Some parts both outside the bounds and inside the clean region may also be painted if it helps reduce
// fragmentation.
void CanvasPrivate::process_redraw(const Geom::IntRect& bounds, Cairo::RefPtr<Cairo::Region> clean, bool interruptible,
                                   bool preemptible) {
    rd.bounds = bounds;
    rd.clean = std::move(clean);
    rd.interruptible = interruptible;
    rd.preemptible = preemptible;

    // Assert that we do not render outside of store.
    assert(rd.store.rect.contains(rd.bounds));

    // Get the region we are asked to paint.
    auto region = Cairo::Region::create(geom_to_cairo(rd.bounds));
    region->subtract(rd.clean);

    // Get the list of rectangles to paint, coarsened to avoid fragmentation.
    rd.rects = coarsen(region, std::min<int>(rd.coarsener_min_size, rd.tile_size / 2),
                       std::min<int>(rd.coarsener_glue_size, rd.tile_size / 2), rd.coarsener_min_fullness);

    // Put the rectangles into a heap sorted by distance from mouse.
    std::make_heap(rd.rects.begin(), rd.rects.end(), rd.getcmp());
    // Adjust the effective tile size proportional to the painting area.
    double adjust = (double)cairo_to_geom(region->get_extents()).maxExtent() / rd.visible.maxExtent();
    adjust = std::clamp(adjust, 0.3, 1.0);
    rd.effective_tile_size = rd.tile_size * adjust;
}

// Process rectangles until none left or timed out.
void CanvasPrivate::render_tile(int debug_id) {
    rd.mutex.lock();

    std::string fc_str;
    FrameCheck::Event fc;
    if (rd.debug_framecheck) {
        fc_str = "render_thread_" + std::to_string(debug_id + 1);
        fc = FrameCheck::Event(fc_str.c_str());
    }

    while (true) {
        // If we've run out of rects, try to start a new redraw cycle.
        if (rd.rects.empty()) {
            if (end_redraw()) {
                // More redraw cycles to do.
                continue;
            } else {
                // All finished.
                break;
            }
        }

        // Check for cancellation.
        const auto flags = abort_flags.load(std::memory_order_relaxed);
        const bool soft = flags & (int)AbortFlags::Soft;
        const bool hard = flags & (int)AbortFlags::Hard;
        if (hard || (rd.phase == 3 && soft)) {
            break;
        }

        // Extract the closest rectangle to the mouse.
        std::pop_heap(rd.rects.begin(), rd.rects.end(), rd.getcmp());
        auto rect = rd.rects.back();
        rd.rects.pop_back();

        // Cull empty rectangles.
        if (rect.hasZeroArea()) {
            continue;
        }

        // Cull rectangles that lie entirely inside the clean region.
        // (These can be generated by coarsening; they must be discarded to avoid getting stuck re-rendering the same
        // rectangles.)
        if (rd.clean->contains_rectangle(geom_to_cairo(rect)) == Cairo::Region::Overlap::IN) {
            continue;
        }

        // Lambda to add a rectangle to the heap.
        auto add_rect = [&](const Geom::IntRect& rect) {
            rd.rects.emplace_back(rect);
            std::push_heap(rd.rects.begin(), rd.rects.end(), rd.getcmp());
        };

        // If the rectangle needs bisecting, bisect it and put it back on the heap.
        if (auto axis = bisect(rect, rd.effective_tile_size)) {
            int mid = rect[*axis].middle();
            auto lo = rect;
            lo[*axis].setMax(mid);
            add_rect(lo);
            auto hi = rect;
            hi[*axis].setMin(mid);
            add_rect(hi);
            continue;
        }

        // Extend thin rectangles at the edge of the bounds rect to at least some minimum size, being sure to keep them
        // within the store. (This ensures we don't end up rendering one thin rectangle at the edge every frame while
        // the view is moved continuously.)
        if (rd.preemptible) {
            if (rect.width() < rd.preempt) {
                if (rect.left() == rd.bounds.left())
                    rect.setLeft(std::max(rect.right() - rd.preempt, rd.store.rect.left()));
                if (rect.right() == rd.bounds.right())
                    rect.setRight(std::min(rect.left() + rd.preempt, rd.store.rect.right()));
            }
            if (rect.height() < rd.preempt) {
                if (rect.top() == rd.bounds.top())
                    rect.setTop(std::max(rect.bottom() - rd.preempt, rd.store.rect.top()));
                if (rect.bottom() == rd.bounds.bottom())
                    rect.setBottom(std::min(rect.top() + rd.preempt, rd.store.rect.bottom()));
            }
        }

        // Mark the rectangle as clean.
        updater->mark_clean(rect);

        rd.mutex.unlock();

        // Paint the rectangle.
        paint_rect(rect);

        rd.mutex.lock();

        // Check for timeout.
        if (rd.interruptible) {
            auto now = g_get_monotonic_time();
            auto elapsed = now - rd.start_time;
            if (elapsed > rd.render_time_limit * 1000) {
                // Timed out. Temporarily return to GTK main loop, and come back here when next idle.
                rd.timeoutflag = true;
                break;
            }
        }
    }

    if (rd.debug_framecheck && rd.timeoutflag) {
        fc.subtype = 1;
    }

    rd.numactive--;
    const bool done = rd.numactive == 0;

    rd.mutex.unlock();

    if (done) {
        rd.rects.clear();
        sync.signalExit();
    }
}

bool CanvasPrivate::end_redraw() {
    switch (rd.phase) {
        case 0:
            rd.phase++;
            return init_redraw();

        case 1:
            if (!updater->report_finished()) {
                rd.phase++;
            }
            return init_redraw();

        case 2:
            return false;

        default:
            assert(false);
            return false;
    }
}

void CanvasPrivate::paint_rect(const Geom::IntRect& rect) {
    // Make sure the paint rectangle lies within the store.
    assert(rd.store.rect.contains(rect));

    auto paint = [&, this](bool need_background, bool outline_pass) {
        auto surface = graphics->request_tile_surface(rect, true);
        if (!surface) {
            sync.runInMain([&] {
                if (prefs.debug_logging) std::cout << "Blocked - buffer mapping" << std::endl;
                if (q->get_opengl_enabled()) q->make_current();
                surface = graphics->request_tile_surface(rect, false);
            });
        }

        auto on_error = [&, this](const char* err) {
            std::cerr << "paint_rect: " << err << std::endl;
            sync.runInMain([&] {
                if (q->get_opengl_enabled()) q->make_current();
                graphics->junk_tile_surface(std::move(surface));
                surface = graphics->request_tile_surface(rect, false);
                paint_error_buffer(surface);
            });
        };

        try {
            paint_single_buffer(surface, rect, need_background, outline_pass);
        } catch (const std::bad_alloc& e) {
            // Note: std::bad_alloc actually indicates a Cairo error that occurs regularly at high zoom, and we must
            // handle it. See https://gitlab.com/inkscape/inkscape/-/issues/3975
            on_error(e.what());
        } catch (const Cairo::logic_error& e) {
            on_error(e.what());
        }

        return surface;
    };

    // Create and render the tile.
    Tile tile;
    tile.fragment.affine = rd.store.affine;
    tile.fragment.rect = rect;
    tile.surface = paint(rd.background_in_stores_required, false);
    if (outlines_enabled) {
        tile.outline_surface = paint(false, true);
    }

    // Introduce an artificial delay for each rectangle.
    if (rd.redraw_delay) g_usleep(*rd.redraw_delay);

    // Stick the tile on the list of tiles to reap.
    {
        auto g = std::lock_guard(rd.tiles_mutex);
        rd.tiles.emplace_back(std::move(tile));
    }
}

void CanvasPrivate::paint_single_buffer(const Cairo::RefPtr<Cairo::ImageSurface>& surface, const Geom::IntRect& rect,
                                        bool need_background, bool outline_pass) {
    // Create Cairo context.
    auto cr = Cairo::Context::create(surface);
    // Clear background.
    cr->save();
    if (need_background) {
        Graphics::paint_background(Fragment{rd.store.affine, rect}, pi, rd.page, rd.desk, cr);
    } else {
        cr->set_operator(Cairo::Context::Operator::CLEAR);
        cr->paint();
    }
    cr->restore();

    // Render drawing on top of background.
    auto buf = CanvasItemBuffer{rect, scale_factor, cr, outline_pass};
    canvasitem_ctx->root()->render(buf);

    // Apply CMS transform for the screen. This rarely is used by modern desktops, but sometimes
    // the user will apply an RGB transform to color correct their screen. This happens now, so the
    // drawing plus all other canvas items (selection boxes, handles, etc) are also color corrected.
    if (rd.cms_transform && rd.cms_transform->isValid()) {
        rd.cms_transform->do_transform(surface->get_width(), surface->get_height(), surface->get_data(),
                                       surface->get_data(), surface->get_stride(), surface->get_stride());
    }

    // Paint over newly drawn content with a translucent random colour.
    if (rd.debug_show_redraw) {
        cr->set_source_rgba((rand() % 256) / 255.0, (rand() % 256) / 255.0, (rand() % 256) / 255.0, 0.2);
        cr->set_operator(Cairo::Context::Operator::OVER);
        cr->paint();
    }
}

void CanvasPrivate::paint_error_buffer(const Cairo::RefPtr<Cairo::ImageSurface>& surface) {
    // Paint something into surface to represent an "error" state for that tile.
    // Currently just paints solid black.
    auto cr = Cairo::Context::create(surface);
    cr->set_source_rgb(0, 0, 0);
    cr->paint();
}

// Qt-specific method stubs
void Canvas::setDesktop(SPDesktop* desktop) {
    _desktop = desktop;
}

class CanvasItemContext* Canvas::canvasItemContext() const {
    return &d->canvasitem_ctx.value();
}

void Canvas::setupCanvasItems() {
    // Skip if already set up (idempotent)
    // if (_ready) {
    // return;
    // }

    // Create canvas item groups matching SPDesktop structure
    // These are the Inkscape CanvasItem scene graph nodes

    // Create context (nullptr canvas for Qt - no GTK widget available).
    // This auto-creates the root CanvasItemGroup internally.
    // _canvasItemContext = std::make_unique<CanvasItemContext>(this);
    CanvasItemGroup* root = canvasItemContext()->root();
    root->set_name("CanvasItemRoot");

    // Catchall must be the LOWEST item (first child) to catch all unhandled events
    // This matches GTK behavior where catchall is created before other groups
    // The catchall contains all points, so it must be at the bottom of the z-order
    // to allow other items to be picked first
    _canvas_catchall = new CanvasItemCatchall(root);
    // _canvas_catchall->set_name("CanvasItemCatchall");

    // Page background and foreground
    _canvas_group_pages_bg = new CanvasItemGroup(root);
    // Group for grids rendered behind the drawing
    _canvas_group_grids_below = new CanvasItemGroup(root);
    // Group for actual SVG drawing
    _canvas_group_drawing = new CanvasItemGroup(root);
    // page border
    _canvas_group_pages_fg = new CanvasItemGroup(root);
    // Group for grids
    _canvas_group_grids = new CanvasItemGroup(root);
    // Group for guides
    _canvas_group_guides = new CanvasItemGroup(root);
    // Group for sketch/temporary drawing
    _canvas_group_sketch = new CanvasItemGroup(root);
    // Group for temporary items
    _canvas_group_temp = new CanvasItemGroup(root);
    // Root group for controls (handles, knots, nodes) - MUST BE LAST to be on top in z-order
    _canvas_group_controls = new CanvasItemGroup(root);

    _canvas_group_pages_bg->set_name("CanvasItemGroup:PagesBg");       // Page backgrounds
    _canvas_group_drawing->set_name("CanvasItemGroup:Drawing");        // The actual SVG drawing.
    _canvas_group_pages_fg->set_name("CanvasItemGroup:PagesFg");       // Page borders, when on top.
    _canvas_group_grids->set_name("CanvasItemGroup:Grids");            // Grids.
    _canvas_group_grids_below->set_name("CanvasItemGroup:GridsBelow"); // Grids rendered behind the drawing.
    _canvas_group_guides->set_name("CanvasItemGroup:Guides");          // Guides.
    _canvas_group_sketch->set_name("CanvasItemGroup:Sketch");          // Temporary items before becoming permanent.
    _canvas_group_temp->set_name("CanvasItemGroup:Temp");              // Temporary items that disappear by themselves.
    _canvas_group_controls->set_name("CanvasItemGroup:Controls");      // Controls (handles, knots, rectangles, etc.).

    _canvas_group_sketch->set_pickable(false); // Temporary items are not pickable!
    _canvas_group_temp->set_pickable(false);   // Temporary items are not pickable!

    // The CanvasItemDrawing will be created by QtDesktopAdapter when document is set
}

CanvasItemGroup* Canvas::canvasGroupControls() const {
    return _canvas_group_controls;
}
CanvasItemGroup* Canvas::canvasGroupDrawing() const {
    return _canvas_group_drawing;
}
CanvasItemGroup* Canvas::canvasGroupGrids() const {
    return _canvas_group_grids;
}
CanvasItemGroup* Canvas::canvasGroupGridsBelow() const {
    return _canvas_group_grids_below;
}
CanvasItemGroup* Canvas::canvasGroupGuides() const {
    return _canvas_group_guides;
}
CanvasItemGroup* Canvas::canvasGroupTemp() const {
    return _canvas_group_temp;
}
CanvasItemGroup* Canvas::canvasGroupSketch() const {
    return _canvas_group_sketch;
}

void Canvas::setColours(uint32_t page, uint32_t desk, uint32_t border) {
    d->page = page;
    d->desk = desk;
    // d->border = border;
    queue_draw();
}

Geom::Point Canvas::windowToCanvas(const QPointF& windowPos) const {
    return Geom::Point(windowPos.x(), windowPos.y());
}

QPoint Canvas::canvasToWindow(const Geom::Point& canvasPos) const {
    return QPoint(static_cast<int>(canvasPos.x()), static_cast<int>(canvasPos.y()));
}

Geom::Affine Canvas::windowToCanvasTransform() const {
    return canvasToWindowTransform().inverse();
}

Geom::Affine Canvas::canvasToWindowTransform() const {
    return Geom::Affine(_affine);
}

void Canvas::set_cursor(const std::string& cursor_name) {
    // SVG cursor files (e.g. "select.svg", "rotate.svg") — load and render.
    if (cursor_name.size() >= 4 && cursor_name.compare(cursor_name.size() - 4, 4, ".svg") == 0) {
        setCursor(Inkscape::load_svg_cursor_qt(cursor_name, devicePixelRatioF()));
    } else {
        g_warning("Canvas: Unknown cursor type requested: '%s'", cursor_name.c_str());
    }
}

void Canvas::set_cursor(Qt::CursorShape shape) {
    setCursor(shape);
}

void Canvas::grab_focus() {
    setFocus();
}

bool Canvas::has_focus() const {
    return hasFocus();
}

void Canvas::handleKeyPress(QKeyEvent* event) {
    keyPressEvent(event);
    // on_key_pressed(event->key(), 0, static_cast<int>(event->modifiers()));
}

// Qt-specific OpenGL helpers
void Canvas::ensureWidgetFbo(int w, int h) {
    if (d->_widgetFbo && d->_widgetFboW == w && d->_widgetFboH == h) return;

    // Use renderbuffers for both color and stencil — avoids macOS Metal's
    // glTexImage2D restriction on textures with FBO attachment history.
    if (d->_widgetFbo) {
        glDeleteFramebuffers(1, &d->_widgetFbo);
        d->_widgetFbo = 0;
    }
    if (d->_widgetColorRb) {
        glDeleteRenderbuffers(1, &d->_widgetColorRb);
        d->_widgetColorRb = 0;
    }
    if (d->_widgetStencil) {
        glDeleteRenderbuffers(1, &d->_widgetStencil);
        d->_widgetStencil = 0;
    }
    while (glGetError() != GL_NO_ERROR) {
    }

    glGenRenderbuffers(1, &d->_widgetColorRb);
    glBindRenderbuffer(GL_RENDERBUFFER, d->_widgetColorRb);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, w, h);

    glGenRenderbuffers(1, &d->_widgetStencil);
    glBindRenderbuffer(GL_RENDERBUFFER, d->_widgetStencil);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, w, h);
    while (glGetError() != GL_NO_ERROR) {
    }

    glGenFramebuffers(1, &d->_widgetFbo);
    glBindFramebuffer(GL_FRAMEBUFFER, d->_widgetFbo);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, d->_widgetColorRb);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, d->_widgetStencil);

    GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    if (status != GL_FRAMEBUFFER_COMPLETE) {
        glDeleteFramebuffers(1, &d->_widgetFbo);
        d->_widgetFbo = 0;
        glDeleteRenderbuffers(1, &d->_widgetColorRb);
        d->_widgetColorRb = 0;
        glDeleteRenderbuffers(1, &d->_widgetStencil);
        d->_widgetStencil = 0;
        return;
    }

    d->_widgetFboW = w;
    d->_widgetFboH = h;
}

} // namespace Inkscape::UI::Widget
