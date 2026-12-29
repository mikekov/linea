// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * This is main window content
 */

#ifndef LINEA_UI_DESKTOP_WIDGET_H
#define LINEA_UI_DESKTOP_WIDGET_H

#include <QDragEnterEvent>
#include <QDropEvent>
#include <QSettings>
#include <QStackedWidget>
#include <QWidget>
#include <memory>
#include <string>
#include <unordered_map>
#include <sigc++/scoped_connection.h>
#include <2geom/int-point.h>

#include "message.h"
#include "qt/ui/canvas-frame.h"
#include "qt/ui/color-palette-options.h"
#include "qt/ui/color-palette-panel.h"
#include "qt/ui/color-palette-widget.h"
#include "qt/ui/tab-strip.h"
#include "ui/desktop/left-panel.h"
#include "ui/desktop/right-panel.h"
#include "ui/widget/main-toolbar.h"
#include "ui/widget/notification-bar.h"
#include "ui/widget/overlay-layout.h"

QT_BEGIN_NAMESPACE
class QWindow;
QT_END_NAMESPACE

class QToolButton;
class QLineEdit;

namespace Ui {
class SPDesktopWidget;
}

class LineaWindow;
class SPDesktop;
namespace Linea::UI::Widget {
class Canvas;
}
namespace Glib {
class ustring;
}

namespace Linea::UI {
class ConsolePanel;
class XmlTreeWidget;
class ObjectTreeView;
enum class VirtualNodeType;
class NumberEdit;
class PanelSwitch;
class WelcomePage;
class SPDesktopWidget;
} // namespace Linea::UI

namespace Linea {
struct PresentationState;
}

/**
 * QWidget container wrapper for embedding QWindow (e.g., QOpenGLWindow)
 * in a QWidget hierarchy using QWidget::createWindowContainer.
 */
class Linea::UI::SPDesktopWidget : public QWidget {
    Q_OBJECT

public:
    explicit SPDesktopWidget(Linea::UI::Widget::Canvas* canvas, LineaWindow* parent);
    ~SPDesktopWidget() override;

    // Window access
    LineaWindow* get_window() const { return _window; }

    // Canvas access
    Linea::UI::Widget::Canvas* get_canvas() const { return _canvas; }

    // Desktop access
    SPDesktop* get_desktop() const { return _desktop; }
    const std::vector<SPDesktop*>& get_desktops() const { return _desktops; }

    // Desktop management
    void addDesktop(SPDesktop* desktop, int pos = -1);
    void removeDesktop(SPDesktop* desktop);
    void switchDesktop(SPDesktop* desktop);
    void advanceTab(int by);
    void refreshTabTitle(SPDesktop* desktop);
    void refreshDocumentTitle(SPDesktop* desktop);
    void connectDocumentTitleSignals(SPDesktop* desktop, SPDocument* doc);

    // Window size
    Geom::IntPoint getWindowSize() const;
    void setWindowSize(const Geom::IntPoint& size);

    // Window presentation
    void presentWindow();
    void setWindowTransient(QWidget& window, int transient_policy = 1);
    void toggleDialogs();
    bool dialogsVisible() const;
    bool dialogsFloating() const { return !dialogsDocked(); }
    void toggleHomePage();
    bool isHomePageVisible() const { return _desktop == nullptr; }
    // color palette on the right
    void toggleColorPalette();
    bool colorPaletteVisible() const { return _colorPaletteVisible; }
    // object tree / XML tree switch in the left panel
    void toggleXmlTree();
    bool xmlTreeShown() const;
    // Select a virtual node in the object tree, opening its properties panel.
    void selectVirtualNode(Linea::UI::VirtualNodeType type);
    // Expand all object tree nodes, or collapse them all if any are expanded.
    void toggleObjectTreeExpansion();
    bool objectTreeAnyExpanded() const;
    void toggleObjectTreeLayersOnly();
    bool objectTreeLayersOnly() const;
    // console panel at the bottom
    Linea::UI::ConsolePanel* consolePanel() const { return _consolePanel; }
    void toggleConsolePanel();
    bool isConsolePanelVisible() const;
    // canvas rulers
    void toggleRulers();
    bool rulersVisible() const;
    void updatePanelMargins();

    // Messages and dialogs
    void setMessage(Linea::MessageType type, const char* message);
    void showInfoDialog(const Glib::ustring& message);
    bool warnDialog(const Glib::ustring& text);

    // Coordinate status
    void viewSetPosition(Geom::Point p);
    void setCoordinateStatus(Geom::Point p);

    // Canvas updates
    void updateZoom(double zoom);
    void updateRotation(double angle);
    void updateRulers();
    void toggleScrollbars();

    // Focus
    void onFocus(bool has_focus);

    // toolbars
    Glib::ustring* get_toolbar_by_name(const Glib::ustring& name) { return 0; }

    // Settings
    void saveSettings();
    void restoreSettings();

    // Notifications
    void showInfo(const QString& operation, const QString& msg);
    void showError(const QString& operation, const QString& msg);
    void showError(const QString& operation, const QString& filename, const QString& msg);

protected:
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dropEvent(QDropEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    bool dialogsDocked() const;
    void dockPanels(bool dock);
    void showTabStrip();
    void updateEmptyStateVisibility();
    Linea::UI::OverlayLayout::Mode toolbarPanelMode() const;

    Ui::SPDesktopWidget* _ui = nullptr;
    LineaWindow* _window = nullptr;
    Linea::UI::Widget::Canvas* _canvas = nullptr; // canvas of the first desktop (bootstrap only)
    CanvasFrame* _canvasFrame = nullptr;             // hosts rulers + canvas stack
    std::unordered_map<SPDesktop*, Linea::UI::Widget::Canvas*> _canvasForDesktop; // desktop → its canvas
    LeftPanel* _leftPanel = nullptr;
    RightPanel* _rightPanel = nullptr;
    MainToolbar* _toolbar = nullptr;
    WelcomePage* _welcomePage = nullptr;
    ColorPaletteWidget* _colorPalette = nullptr;
    ColorPalettePanel* _colorPalettePanel = nullptr;
    Linea::UI::ConsolePanel* _consolePanel = nullptr;
    NotificationBar* _notificationBar = nullptr;

    // Desktop management
    std::vector<SPDesktop*> _desktops;
    SPDesktop* _desktop = nullptr;
    int _homeDesktopIndex = -1; // remember which desktop was active before home page was shown
    QWidget* _tabStripBar = nullptr; // container styling the strip row (border/shadow)
    TabStrip* _tabStrip = nullptr;
    QWidget* _homeTab = nullptr; // pinned first tab that shows the home page
    std::unordered_map<SPDesktop*, QWidget*> _tabHandles;

    bool _rulersShown() const;
    void _leaveHomePage();

    // Per-desktop signal connections
    std::unordered_map<SPDesktop*, sigc::scoped_connection> _docModifiedConns;
    std::unordered_map<SPDesktop*, sigc::scoped_connection> _docFilenameConns;
    std::unordered_map<SPDesktop*, sigc::scoped_connection> _docReplacedConns;
    std::unordered_map<SPDesktop*, sigc::scoped_connection> _desktopDestroyConns;

    QWidget* _tabForDesktop(SPDesktop* desktop) const;
    QString _tabTitle(SPDesktop* desktop) const;

    // Update all sidebars to reflect the given desktop (or null to clear them)
    void _updatePanelsForDesktop(SPDesktop* desktop);
    void _clearPanels();
    void _updateBothPanels();

    // Color palette
    void _applyPalette(int index);
    void _applyTileSize(Linea::UI::ColorPaletteOptions::TileSize size);
    // Document swatch strip: the document's swatches shown above the palette
    sigc::scoped_connection _swatchesChanged;
    void _refreshDocumentSwatches();

    // Virtual-node tool auto-switching (Pages → Pages tool, Grids → Grid tool)
    void _switchToVirtualTool(const std::string& tool);
    void _restorePreviousTool();

    // Settings
    QSettings* _settings = nullptr;
    QWidget* _canvasContainer = nullptr;
    OverlayLayout* _overlayLayout = nullptr;

    // Selection sync
    sigc::scoped_connection _selectionChanged;
    sigc::scoped_connection _layerChanged;
    sigc::scoped_connection _stateChanged;
    sigc::scoped_connection _styleChanged;
    sigc::scoped_connection _desktopStyleChanged;
    sigc::scoped_connection _desktopToolChanged;

    bool _colorPaletteVisible = true;

    std::string _pagesPreviousTool;
    std::string _virtualTool;
};

#endif // LINEA_UI_DESKTOP_WIDGET_H
