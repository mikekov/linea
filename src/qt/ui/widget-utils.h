// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * Small shared helpers for Qt panel widgets.
 */

#ifndef LINEA_UI_WIDGET_UTILS_H
#define LINEA_UI_WIDGET_UTILS_H

#include <QObject>
#include <QPoint>
#include <QScrollArea>
#include <QSize>
#include <functional>
#include <vector>

class QAbstractButton;
class QLineEdit;
class QColor;
class QPainter;
class QRect;
class QResizeEvent;
class QScrollBar;
class QString;
class QWidget;
class QLayout;

namespace Linea::UI {

constexpr QSize defaultButtonSize = {24, 24};
constexpr QSize defaultIconSize = {16, 16};

/**
 * Apply left/right padding as content margins to a widget's layout, leaving
 * the top/bottom margins untouched. Used to inset child panels of properties
 * panels. Does nothing if the widget has no layout.
 */
void applyHorizontalPadding(QWidget* widget, int left, int right);

/**
 * Keep `follower`'s visibility in sync with `leader`'s. An event filter is
 * installed on `leader` so that any subsequent setVisible() call on it (e.g.
 * by the Binder's visibility rules) is mirrored onto `follower`. The follower
 * is also synced immediately to the leader's current state.
 *
 * The filter object is parented to `follower`, so it is destroyed with it.
 */
void syncVisibility(QWidget* follower, QWidget* leader);

/**
 * Same as syncVisibility, but `follower` stays visible while ANY of the
 * `leaders` is visible — it hides only when all of them are hidden.
 */
void syncVisibilityAny(QWidget* follower, std::vector<QWidget*> leaders);

/**
 * Fix the size of `QToolButton`s to `size` (default 24x24) throughout the
 * widget's own layout tree: every tool button sitting in `column` of any
 * `QGridLayout`, plus every tool button placed directly in a `QBoxLayout`.
 * Traversal descends into plain QWidget/QFrame containers declared in the
 * same .ui (e.g. a subGrid inside a container) but not into custom child
 * widgets, which call this on themselves. Stylesheet size constraints can't
 * do this under the macOS style — it treats them as contents-box sizes — so
 * the panels apply it in code after setupUi().
 */
void fixColumnToolButtons(QWidget* widget, int column = 5, QSize size = defaultButtonSize);

/**
 * Give `edit`'s embedded action icons (added via QLineEdit::addAction) a
 * hover state Qt doesn't provide: the Midlight background color fades in
 * behind the icon and a pointing-hand cursor is shown. Does nothing while
 * the line edit is disabled. Call after addAction(); an event filter is
 * installed on each embedded button, parented to it.
 */
void highlightEmbeddedIconsOnHover(QLineEdit* edit);

/**
 * Companion for a QScrollArea that hides the scroll bar for `orientation`
 * whenever there is nothing to scroll (maximum() == 0):
 *
 * - Reserved (default): for a QScrollArea using Qt::ScrollBarAlwaysOn — keeps
 *   the gutter reserved so content size is stable, but hides the scroll bar
 *   itself whenever there is nothing to scroll. The scroll area force-shows
 *   the bar on every layout pass, so visibility is re-applied after
 *   LayoutRequest/Resize events on the area and its viewport. Only manages
 *   the bar while the policy is ScrollBarAlwaysOn — switching the policy
 *   (e.g. ScrollBarAlwaysOff) is left to Qt.
 *
 * - Overlay: sets Qt::ScrollBarAlwaysOff on the scroll area so no gutter space
 *   is reserved, and floats a QScrollBar directly over the viewport edge
 *   (right edge for Qt::Vertical, bottom edge for Qt::Horizontal) whenever
 *   content is scrollable.
 *
 * Parented to the scroll area; construct it and forget it. setForceHidden()
 * additionally suppresses the bar even when content is scrollable.
 */
class ScrollBarAutoHide : public QObject {
public:
    enum Mode { Reserved, Overlay };

    explicit ScrollBarAutoHide(QScrollArea* scrollArea, Mode mode = Reserved,
                               Qt::Orientation orientation = Qt::Vertical);
    void setForceHidden(bool hidden);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void apply();
    void scheduleApply();
    void updateOverlayGeometry();

    QScrollArea* _scrollArea;
    QScrollBar* _bar;
    QScrollBar* _overlayBar = nullptr;
    Mode _mode;
    Qt::Orientation _orientation;
    bool _forceHidden = false;
    bool _applyScheduled = false;
};

/**
 * A QScrollArea that automatically fits its height to its content.
 *
 * Re-measures the content whenever it changes (LayoutRequest, Show,
 * StyleChange, FontChange) or the area resizes: the content is polished,
 * resized to the viewport width (or its own minimum width), and the area's
 * height is pinned to the content's height-for-width or sizeHint height.
 *
 * `maxContentHeight` caps the fitted height; content taller than the cap
 * scrolls. 0 (default) means uncapped — the area always matches content.
 *
 * Use with widgetResizable off and a size policy of (Expanding, Fixed).
 */
class FitHeightScrollArea : public QScrollArea {
    Q_OBJECT
    Q_PROPERTY(int maxContentHeight READ maxContentHeight WRITE setMaxContentHeight)

public:
    explicit FitHeightScrollArea(QWidget* parent = nullptr);

    void setWidget(QWidget* content);

    /// Re-measure the content and update the fitted height immediately.
    /// Automatic on content/layout changes; call explicitly when the height
    /// must be correct synchronously (e.g. before a size-driven animation).
    void resync();

    int maxContentHeight() const { return _maxContentHeight; }
    void setMaxContentHeight(int px);

protected:
    void resizeEvent(QResizeEvent* event) override;
    bool event(QEvent* event) override;

private:
    void syncContentSize();

    int _maxContentHeight = 0;
};

/**
 * Restore `window`'s position and size from preferences under `prefsPath`
 * (keys x, y, width, height) and persist them on subsequent move, resize,
 * and close. If the saved position lands on a display that is not
 * connected — or leaves the title bar off-screen — the window is moved
 * back onto a visible screen (largest overlap, else the parent's screen).
 *
 * `defaultSize` is used when no usable size was stored yet; pass an
 * invalid QSize to keep the widget's own default.
 *
 * An event filter is installed on `window`, parented to it, so the
 * tracking dies with the window.
 */
void persistGeometry(QWidget* window, const char* prefsPath, QSize defaultSize = {});

/**
 * Clamp `pos` so a popup of `size` placed there stays inside the available
 * geometry of the screen containing that point (primary screen if none),
 * keeping a small margin from the screen edges.
 */
void ensurePopupOnScreen(QPoint& pos, QSize size);

/**
 * Return a copy of @a color with its alpha replaced by @a alpha (0.0-1.0).
 */
QColor colorWithAlpha(QColor color, float alpha);

/**
 * Draw `text` in `color`, clipped to and aligned inside `rect`. If the text
 * is wider than the rect, the right edge fades out via an alpha gradient
 * instead of eliding with "..." (the painter's font must already be set).
 */
void paintFadedText(QPainter& painter, const QRect& rect, const QString& text, const QColor& color, int flags);

/**
 * Settle `widget`'s layout geometry synchronously after visibility changes.
 *
 * setVisible() takes effect at the next paint, but the geometry it implies
 * only settles when queued LayoutRequests are delivered on a later
 * event-loop pass — a repaint landing in between shows widgets at their old
 * positions with gaps where hidden rows were.
 *
 * Pending Polish/FontChange/StyleChange events are delivered to the parent
 * subtree first — QLabel caches its sizeHint until FontChange, so a layout
 * run before delivery computes stale geometry and re-runs (visibly) when
 * the events finally arrive. Then LayoutRequests are delivered to the
 * widget and each ancestor, innermost first — the same work the event loop
 * would do a frame later. (layout->activate() alone is NOT equivalent: it
 * does not re-assign widget sizes from updated sizeHints — the
 * LayoutRequest path does; and a global sendPostedEvents(nullptr, ...)
 * drains only the queue as-posted, while resizes during the flush post new
 * requests.)
 */
void settleLayout(QWidget* widget);

class Expander;

/**
 * Resync every visible widget's WA_UnderMouse to where the cursor actually is.
 * Popup windows grab the mouse while open, so a widget the cursor left during
 * the grab never gets a Leave event and its hover state sticks — Qt only
 * synthesizes Enter for the widget under the cursor when the grab ends.
 */
void resyncHoverStates();

/**
 * App-level event filter that runs resyncHoverStates() whenever a Qt::Popup
 * window (QMenus, custom popups) hides — clears the stuck :hover state that
 * popup-grab leaves on tool buttons. Install once on the application object;
 * parented to it.
 */
class PopupHoverFix final : public QObject {
public:
    explicit PopupHoverFix(QObject* parent)
        : QObject(parent) {}

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
};

/**
 * Wire `expander` to expand/collapse `containers` with a smooth height
 * animation, seeding `expander`'s state from preferences under `prefsPath`
 * (if non-empty) and persisting it on toggle. All containers share one
 * state and animate in sync — they make up a single logical section.
 * The expander owns its own icon/state — clicking it flips the section.
 *
 * Returns a predicate querying the current expanded state (suitable for
 * composing into `Binder::visibleWhen` rules alongside other conditions).
 */
std::function<bool()> setupCollapsibleSection(Expander* expander, std::vector<QWidget*> containers,
                                              const char* prefsPath = nullptr, bool defaultExpanded = false);

} // namespace Linea::UI

#endif // LINEA_UI_WIDGET_UTILS_H
