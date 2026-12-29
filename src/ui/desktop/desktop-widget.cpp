// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * QWidget container wrapper implementation.
 */

#include "desktop-widget.h"

#include <QActionGroup>
#include <QDataStream>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QKeyEvent>
#include <QMessageBox>
#include <QMimeData>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>
#include <vector>
#include <giomm.h>

#include "actions/action-registry.h"
#include "actions/actions-tools.h"
#include "color-palette-options.h"
#include "color-palette-panel.h"
#include "color-palette-widget.h"
#include "colors/color.h"
#include "desktop-style.h"
#include "desktop.h"
#include "dialog/xml-settings-dialog.h"
#include "document-undo.h"
#include "document.h"
#include "feature-support.h"
#include "interpreter.h"
#include "layer-manager.h"
#include "linea-application.h"
#include "object-tree-view.h"
#include "object/sp-namedview.h"
#include "preferences.h"
#include "props/selection-state-model.h"
#include "qt/ui/console/console-completer.h"
#include "qt/ui/console/console-panel.h"
#include "qt/ui/console/console-widget.h"
#include "qt/ui/document-properties-panel.h"
#include "qt/ui/tab-strip.h"
#include "qt/ui/welcome-page.h"
#include "selection.h"
#include "style-helpers.h"
#include "style-internal.h"
#include "ui/clipboard.h"
#include "ui/desktop/update-paint-indicator.h"
#include "ui/dialog/global-palettes.h"
#include "ui/drag-and-drop.h"
#include "ui/util.h"
#include "ui/widget/canvas.h"
// QOpenGLWidget must come after epoxy/gl.h (pulled in by canvas.h).
#include <QOpenGLWidget>
#include "ui/widget/collapsible-panel.h"
#include "ui/widget/main-toolbar.h"
#include "ui/widget/overlay-layout.h"
#include "ui_desktop-widget.h"
#include "util/style-utils.h"

constexpr int PANEL_MARGIN = 10;
constexpr int LEFT_PANEL_WIDTH = 450;
constexpr int RIGHT_PANEL_WIDTH = 450;

namespace Linea::UI {

/// Map a ColorPaletteOptions::TileSize to pixel size for the palette swatches.
static int tileSizePixels(ColorPaletteOptions::TileSize size) {
    switch (size) {
        case ColorPaletteOptions::TileSize::Small:
            return 11;
        case ColorPaletteOptions::TileSize::Medium:
            return 15;
        case ColorPaletteOptions::TileSize::Large:
            return 21;
    }
    return 15;
}

SPDesktopWidget::SPDesktopWidget(Linea::UI::Widget::Canvas* canvas, LineaWindow* parent)
    : QWidget(parent)
    , _ui(new Ui::SPDesktopWidget())
    , _window(parent)
    , _canvas(canvas)
    , _settings{new QSettings(QSettings::UserScope, "Linea", "LineaDraw", this)} {
    _ui->setupUi(this);

    // canvasContainer and CanvasFrame come from the UI file. CanvasFrame hosts
    // the tab strip in its header row (created in its constructor).
    _canvasContainer = _ui->canvasContainer;
    _canvasFrame = _ui->canvasFrame;

    // Construct the first QOpenGLWidget while the window is still hidden:
    // adding one to an already-visible window makes Qt recreate the window
    // surface synchronously — a full-window flash when the first document
    // opens. Its mere existence marks the surface as GL-capable, so keep it
    // alive (hidden) for the window's lifetime.
    auto glMarker = new QOpenGLWidget(_canvasContainer);
    glMarker->setFixedSize(0, 0);
    glMarker->hide();

    this->installEventFilter(this);

    // Create overlay layout for canvas and panels, parented to the container.
    // OverlayLayout positions CanvasFrame as the first (canvas) widget that
    // panels overlap / dock against.
    _overlayLayout = new OverlayLayout(_canvasContainer);
    _overlayLayout->addWidget(_canvasFrame);

    // Tab strip is a top-positioned overlay panel, so it sits above the canvas
    // inside the container — out of CanvasFrame, and below/behind nothing.
    _tabStripBar = new QWidget(_canvasContainer);
    _tabStripBar->setProperty("class", "tab-strip");
    _tabStripBar->setAutoFillBackground(true);
    auto stripLayout = new QHBoxLayout(_tabStripBar);
    // 1px bottom margin keeps children off the border-bottom line.
    stripLayout->setContentsMargins(0, 0, 0, 1);
    stripLayout->setSpacing(0);
    Linea::UI::style_overlay_panel(_tabStripBar, _tabStripBar);

    _tabStrip = new TabStrip(_tabStripBar);
    stripLayout->addWidget(_tabStrip);
    _tabStrip->setShowLabels(TabStrip::ShowLabels::Always);
    _tabStrip->setShowCloseButton(true);
    _tabStrip->setRearrangingTabs(TabStrip::Rearrange::Externally);
    _tabStrip->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    _tabStrip->setVisible(true);

    // The home page is the first tab — an icon-only, pinned tab that stays
    // ahead of the document tabs and isn't tracked in _tabHandles.
    _homeTab = _tabStrip->addTab({}, "home-small", 0);
    _tabStrip->setTabTooltip(*_homeTab, tr("Home page"));
    _tabStrip->setTabClosable(*_homeTab, false);
    _tabStrip->setTabMovable(*_homeTab, false);

    // Tab-strip signal connections are set up here once; they reference
    // _desktops/_tabHandles which are populated later by addDesktop().
    connect(_tabStrip, &TabStrip::tabSelectRequested, this, [this](QWidget* tab) {
        if (tab == _homeTab) {
            // Clicking the home tab shows the home page; when it's already
            // shown there's nothing to do (toggleHomePage would jump back).
            if (_desktop) toggleHomePage();
            return;
        }
        for (auto& [dt, handle] : _tabHandles) {
            if (handle == tab) {
                switchDesktop(dt);
                return;
            }
        }
    });

    connect(_tabStrip, &TabStrip::tabCloseRequested, this, [this](QWidget* tab) {
        for (auto& [dt, handle] : _tabHandles) {
            if (handle == tab) {
                LINEA_APP.destroyDesktop(dt);
                return;
            }
        }
    });

    connect(_tabStrip, &TabStrip::tabFloatRequested, this, [this](QWidget* tab) {
        for (auto& [dt, handle] : _tabHandles) {
            if (handle == tab) {
                LINEA_APP.detachDesktopToNewWindow(dt);
                return;
            }
        }
    });

    connect(_tabStrip, &TabStrip::tabRearranged, this, [this](int from, int to) {
        if (from == to || from < 0 || to < 0) return;

        // Keep the home tab pinned at the front if it was dragged away or a
        // document tab was dropped ahead of it.
        auto tabs = _tabStrip->getTabs();
        if (!tabs.empty() && tabs.front() != _homeTab) {
            tabs.erase(std::find(tabs.begin(), tabs.end(), _homeTab));
            tabs.insert(tabs.begin(), _homeTab);
            _tabStrip->setTabsOrder(tabs);
        }

        // Reorder _desktops to mirror the new strip order (minus the home tab)
        std::vector<SPDesktop*> sorted;
        for (auto t : _tabStrip->getTabs()) {
            if (t == _homeTab) continue;
            for (auto& [dt, handle] : _tabHandles) {
                if (handle == t) {
                    sorted.push_back(dt);
                    break;
                }
            }
        }
        if (sorted.size() == _desktops.size()) {
            _desktops = std::move(sorted);
        }
    });

    connect(_tabStrip, &TabStrip::tabMoveRequested, this,
            [this](QWidget* tab, int /*srcIdx*/, TabStrip* srcStrip, int dstIdx) {
                if (srcStrip != _tabStrip) return; // no cross-window moves

                SPDesktop* dt = nullptr;
                for (auto& [d, h] : _tabHandles) {
                    if (h == tab) {
                        dt = d;
                        break;
                    }
                }
                if (!dt) return;

                // dstIdx is a strip index; the home tab occupies index 0, so
                // document positions are offset by one.
                removeDesktop(dt);
                addDesktop(dt, std::max(dstIdx - 1, 0));
            });

    _welcomePage = new WelcomePage(_canvasContainer);
    _welcomePage->setMinimumWidth(400);
    _welcomePage->setMaximumWidth(800);
    _welcomePage->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::MinimumExpanding);
    _welcomePage->layout()->setContentsMargins(10, 35, 10, 50);
    _overlayLayout->setPanelPosition(_welcomePage, OverlayLayout::Position::Center, QSize(640, 480), true,
                                     {PANEL_MARGIN, PANEL_MARGIN, PANEL_MARGIN, PANEL_MARGIN});

    _colorPalettePanel = new ColorPalettePanel(_canvasContainer);
    _colorPalette = _colorPalettePanel->palette();
    _colorPalette->setAlignment(ColorPaletteWidget::Alignment::Vertical);
    _colorPalette->setMargins(5, 5, 0, 5);
    _colorPalettePanel->setResizableEdge(Qt::Edge::LeftEdge);
    _colorPalettePanel->setEdgeHighlight(true);
    connect(_colorPalette, &ColorPaletteWidget::cellClicked, this,
            [this](const auto& color, Qt::KeyboardModifiers modifiers, Qt::MouseButtons buttons) {
                bool stroke = !!(buttons & Qt::LeftButton) == !!(modifiers & Qt::ShiftModifier);
                if (_desktop) {
                    sp_desktop_apply_color(_desktop, color, stroke, _desktop->getTool());
                }
            });
    _overlayLayout->addWidget(_colorPalettePanel);
    auto optWidth = _colorPalette->widthForColumns(1);

    _overlayLayout->setPanelPosition(_colorPalettePanel, OverlayLayout::Position::Right, QSize(optWidth, 0), true);

    // Basic colors (None / black / gray / white) shown above the palette swatches.
    using ColorItem = Linea::UI::Dialog::PaletteFileData::ColorItem;
    std::vector<ColorItem> basicColors{
        ColorItem{Linea::UI::Dialog::PaletteFileData::None{}},
        ColorItem{Linea::Colors::Color::rgb(0x000000)},
        ColorItem{Linea::Colors::Color::rgb(0x7f7f7f)},
        ColorItem{Linea::Colors::Color::rgb(0xffffff)},
    };
    _colorPalette->setBasicColors(std::move(basicColors));

    // Wire the options popup so palette / tile-size changes apply live.
    auto options = _colorPalettePanel->options();
    connect(options, &Linea::UI::ColorPaletteOptions::paletteChanged, this,
            [this](int index) { _applyPalette(index); });
    connect(options, &Linea::UI::ColorPaletteOptions::tileSizeChanged, this,
            [this](Linea::UI::ColorPaletteOptions::TileSize size) { _applyTileSize(size); });

    // Create left and right panels
    _leftPanel = new LeftPanel(_canvasContainer);
    _leftPanel->setMaximumWidth(LEFT_PANEL_WIDTH);
    _overlayLayout->setPanelPosition(_leftPanel, OverlayLayout::Position::Left, QSize(250, 400), true,
                                     {PANEL_MARGIN, 0, PANEL_MARGIN, PANEL_MARGIN});

    _rightPanel = new RightPanel(_canvasContainer);
    _rightPanel->setMaximumWidth(RIGHT_PANEL_WIDTH);
    _overlayLayout->setPanelPosition(_rightPanel, OverlayLayout::Position::Right, QSize(250, 400), true,
                                     {0, PANEL_MARGIN, PANEL_MARGIN, PANEL_MARGIN});

    // Connect resize signals to update layout
    connect(_leftPanel, &CollapsiblePanel::resized, this, [this](QSize) { _overlayLayout->updatePanelGeometry(); });
    connect(_rightPanel, &CollapsiblePanel::resized, this, [this](QSize) { _overlayLayout->updatePanelGeometry(); });
    connect(_colorPalettePanel, &ColorPalettePanel::resized, this,
            [this](QSize) { _overlayLayout->updatePanelGeometry(); });

    // Registered after the side panels so that in docked mode it spans the
    // gap between them and pushes the canvas frame's top edge down.
    _overlayLayout->setPanelPosition(_tabStripBar, OverlayLayout::Position::Top, QSize(0, 24), false);

    // Floating console panel anchored at the bottom of the canvas; resizable
    // from its left/top/right edges, capped at a fixed number of text lines.
    _consolePanel = new ConsolePanel(_canvasContainer);
    _consolePanel->setResizableEdges(Qt::LeftEdge | Qt::TopEdge | Qt::RightEdge);
    // the Bottom position keeps the panel horizontally centered
    _consolePanel->setSymmetricResizeAxes(Qt::Horizontal);
    _consolePanel->setMaxLines(20);
    _consolePanel->setMinColumns(24);
    _consolePanel->console()->showPrompt("> ");
    auto prefs = Linea::Preferences::get();
    const QSize consoleSize(prefs->getInt("/options/console/width", 600), prefs->getInt("/options/console/height", 60));
    _consolePanel->setPreferredSize(consoleSize);
    _overlayLayout->setPanelPosition(_consolePanel, OverlayLayout::Position::Bottom, consoleSize, true,
                                     {PANEL_MARGIN, PANEL_MARGIN, 0, PANEL_MARGIN});
    _overlayLayout->setPanelMode(_consolePanel, OverlayLayout::Mode::Floating);
    connect(_consolePanel, &ConsolePanel::resized, this, [this, prefs](QSize size) {
        _overlayLayout->setPanelSize(_consolePanel, size);
        prefs->setInt("/options/console/width", size.width());
        prefs->setInt("/options/console/height", size.height());
    });
    connect(_consolePanel, &ConsolePanel::closeRequested, _consolePanel, &QWidget::hide);

    // command interpreter backing the console; resolves the active
    // document/desktop/selection through the application singleton
    auto interpreter = new Linea::Interpreter(this);
    ConsoleWidget* console = _consolePanel->console();
    console->setCompleter(new InterpreterCompleter(interpreter, &LINEA_APP, console));
    connect(_consolePanel, &ConsolePanel::commandEntered, interpreter,
            [interpreter](const QString& command) { interpreter->evaluate(command.toStdString(), &LINEA_APP); });
    connect(console, &ConsoleWidget::abortEvaluation, interpreter, &Linea::CommandInterpreter::abort);
    connect(interpreter, &Linea::CommandInterpreter::stdOut, console, &ConsoleWidget::writeStdOut);
    connect(interpreter, &Linea::CommandInterpreter::stdErr, console, &ConsoleWidget::writeStdErr);
    connect(interpreter, &Linea::CommandInterpreter::evaluationFinished, console,
            [console] { console->showPrompt(QStringLiteral("> ")); });

    _consolePanel->hide();

    // Create toolbar and place in center overlay
    _toolbar = new MainToolbar(_canvasContainer);
    _overlayLayout->setPanelPosition(_toolbar, OverlayLayout::Position::Center, QSize(0, 0), false,
                                     {0, 0, PANEL_MARGIN, 0});

    _notificationBar = new NotificationBar(_canvasContainer);
    _notificationBar->setFixedSize(400, 40);
    _overlayLayout->setPanelPosition(_notificationBar, OverlayLayout::Position::Center, QSize(400, 40), false,
                                     {0, 0, PANEL_MARGIN + 70, 0});
    _overlayLayout->setPanelMode(_notificationBar, OverlayLayout::Mode::Floating);
    // do not constrain notification panel - let it overlap other panels
    _overlayLayout->setPanelOverlap(_notificationBar, true);
    _notificationBar->hide();

    // Adjust panel top margins to account for ruler height
    updatePanelMargins();

    // --- Actions ---

    auto& registry = ActionRegistry::get();

    // TODO: remove actions from here
    auto settings_action = registry.createAction(
        ActionSpec<>{"open-settings", "Open Advanced Settings", "Dialog", "Open the settings dialog", "settings"}, [this] {
            auto dialog = std::make_unique<Linea::UI::XmlSettingsDialog>(this);
            dialog->loadPreferences();
            dialog->exec();
        });
    window()->addAction(settings_action);

    // --- Wire panel signals ---

    // Zoom from right panel
    connect(_rightPanel, &RightPanel::zoomChanged, this, [this](double zoom) {
        if (_desktop) _desktop->zoom_absolute(_desktop->current_center(), zoom, true);
    });
    // Rotation from right panel
    connect(_rightPanel, &RightPanel::rotationChanged, this, [this](double angle) {
        if (_desktop) _desktop->rotate(angle);
    });

    // Object tree → pages tool / restore tool
    connect(_leftPanel, &LeftPanel::objectsSelected, this,
            [this](std::vector<SPObject*> objects, Qt::KeyboardModifiers modifiers) {
                _toolbar->setPageToolVisible(false);
                _toolbar->setGridToolVisible(false);
                if (!objects.empty()) _restorePreviousTool();
            });
    connect(_leftPanel, &LeftPanel::virtualNodeSelected, this, [this](int typeInt) {
        auto type = static_cast<VirtualNodeType>(typeInt);
        _toolbar->setPageToolVisible(type == VirtualNodeType::Pages);
        _toolbar->setGridToolVisible(type == VirtualNodeType::Grids);
        if (type == VirtualNodeType::Pages) {
            _switchToVirtualTool("Pages");
        } else if (type == VirtualNodeType::Grids) {
            // don't activate automatically, it's annoying, let user do it
            // _switchToVirtualTool("Grid");
        } else {
            _restorePreviousTool();
        }
        _rightPanel->propertiesPanel()->showProperties(type);
    });

    // Sync dialog-toggle-xml (and any other stateful action) when the panel
    // switch is clicked directly.
    connect(_leftPanel, &LeftPanel::panelSwitchChanged, this, [] { ActionRegistry::get().syncAllActions(); });

    setAcceptDrops(true);

    restoreSettings();

    // Hide the toolbar when starting empty (no desktop); it will be shown
    // again by addDesktop() once a document is loaded.
    updateEmptyStateVisibility();
}

SPDesktopWidget::~SPDesktopWidget() {
    delete _ui;
}

Geom::IntPoint SPDesktopWidget::getWindowSize() const {
    return Geom::IntPoint(QWidget::width(), QWidget::height());
}

void SPDesktopWidget::setWindowSize(const Geom::IntPoint& size) {
    QWidget::resize(size.x(), size.y());
}

// Desktop management helpers

QWidget* SPDesktopWidget::_tabForDesktop(SPDesktop* desktop) const {
    auto it = _tabHandles.find(desktop);
    return it != _tabHandles.end() ? it->second : nullptr;
}

QString SPDesktopWidget::_tabTitle(SPDesktop* desktop) const {
    if (!desktop) return {};
    auto doc = desktop->getDocument();
    if (!doc) return {};

    QString title = QString::fromUtf8(doc->getDocumentName());
    if (doc->isModifiedSinceSave()) title.prepend('*');
    return title;
}

void SPDesktopWidget::refreshDocumentTitle(SPDesktop* desktop) {
    if (!desktop) return;

    refreshTabTitle(desktop);

    if (desktop == _desktop && _window) {
        _window->updateTitle();
    }
}

void SPDesktopWidget::connectDocumentTitleSignals(SPDesktop* desktop, SPDocument* doc) {
    if (!desktop || !doc) return;

    _docModifiedConns[desktop] = doc->connectSavedOrModified([this, desktop] { refreshDocumentTitle(desktop); });
    _docFilenameConns[desktop] =
        doc->connectFilenameSet([this, desktop](const char*) { refreshDocumentTitle(desktop); });
}

void SPDesktopWidget::refreshTabTitle(SPDesktop* desktop) {
    if (!desktop) return;
    auto tab = _tabForDesktop(desktop);
    if (!tab) return;

    const QString title = _tabTitle(desktop);
    _tabStrip->setTabLabel(*tab, title);
    _tabStrip->setTabTooltip(*tab, title);
}

void SPDesktopWidget::showTabStrip() {
#if 0
    // The strip must stay reachable in the "home" state (no active desktop)
    // even with a single document, so its tab can be clicked to return.
    auto visible = true; // _desktops.size() > 0 || (!_desktops.empty() && _desktop == nullptr);
    if (_tabStrip->isVisible() != visible) {
        _tabStrip->setVisible(visible);
        // Re-apply dock state so toolbar mode is updated (floating when tabstrip visible)
        dockPanels(dialogsDocked());
    }
#endif
}

void SPDesktopWidget::addDesktop(SPDesktop* desktop, int pos) {
    if (!desktop) return;

    if (pos < 0 || pos > static_cast<int>(_desktops.size())) {
        pos = static_cast<int>(_desktops.size());
        _desktops.push_back(desktop);
    } else {
        _desktops.insert(_desktops.begin() + pos, desktop);
    }

    desktop->setDesktopWidget(this);

    // Add a tab for this desktop and remember the handle
    // (+1: the home tab occupies strip index 0)
    const QString title = _tabTitle(desktop);
    auto tab = _tabStrip->addTab(title, {}, pos + 1);
    _tabStrip->setTabTooltip(*tab, title);
    _tabHandles[desktop] = tab;

    // Register the desktop's canvas as a page in the canvas stack
    auto canvasWidget = desktop->getCanvas();

    // If this is the first desktop and its canvas is the same as the constructor's canvas,
    // make sure the desktop adapter is set properly for gesture handling
    if (!_canvas) {
        _canvas = canvasWidget;
    }
    if (_canvas == canvasWidget) {
        _canvas->setDesktop(desktop);
    }

    _canvasFrame->connectToCanvas(canvasWidget);
    _canvasForDesktop[desktop] = canvasWidget;

    // Subscribe to the document's save-state and filename signals so both the
    // tab label and the window title stay in sync.
    connectDocumentTitleSignals(desktop, desktop->getDocument());

    showTabStrip();
    updateEmptyStateVisibility();
    switchDesktop(desktop);
}

void SPDesktopWidget::updateEmptyStateVisibility() {
    assert(_toolbar);
    assert(_welcomePage);
    _toolbar->setVisible(_desktop != nullptr);
    _canvasFrame->setVisible(!_desktops.empty());
    _welcomePage->setVisible(_desktop == nullptr);
    // While the home page is shown, its pinned tab is the current one
    // (covers startup and closing the last document, which never pass
    // through toggleHomePage).
    if (_desktop == nullptr) {
        _tabStrip->selectTab(*_homeTab);
    }
    // Idempotent: re-evaluates strip visibility when entering/leaving the
    // home state (single-document strips are only shown while home).
    showTabStrip();
    // Ruler visibility follows _desktop: the toolbar's panel mode (margins
    // only apply while it is floating) and margins must be recomputed too.
    _overlayLayout->setPanelMode(_toolbar, toolbarPanelMode());
    updatePanelMargins();
}

void SPDesktopWidget::removeDesktop(SPDesktop* desktop) {
    if (!desktop) return;

    auto it = std::find(_desktops.begin(), _desktops.end(), desktop);
    if (it == _desktops.end()) return;

    // Determine a replacement active desktop before erasing
    SPDesktop* next = nullptr;
    if (_desktop == desktop && _desktops.size() > 1) {
        int idx = static_cast<int>(std::distance(_desktops.begin(), it));
        int nextIdx = (idx + 1 < static_cast<int>(_desktops.size())) ? idx + 1 : idx - 1;
        next = _desktops[nextIdx];
    }

    // Clear panels before the desktop/document is freed if it was the active one
    if (_desktop == desktop) _clearPanels();

    _desktops.erase(it);
    desktop->setDesktopWidget(nullptr);

    // Remove tab and clean up all per-desktop connections / canvas page
    if (auto tab = _tabForDesktop(desktop)) {
        _tabStrip->removeTab(*tab);
    }
    if (auto it = _canvasForDesktop.find(desktop); it != _canvasForDesktop.end()) {
        _canvasFrame->disconnectFromCanvas(it->second);
        _canvasForDesktop.erase(it);
    }
    _tabHandles.erase(desktop);
    _docModifiedConns.erase(desktop);
    _docFilenameConns.erase(desktop);
    _docReplacedConns.erase(desktop);
    _desktopDestroyConns.erase(desktop);

    showTabStrip();

    if (_desktop == desktop) {
        _desktop = nullptr;
        updateEmptyStateVisibility();
        if (next) {
            switchDesktop(next);
        } else if (_window) {
            // Clear the window's cached document/desktop before the desktop is
            // destroyed; the window itself remains open and empty.
            _window->setActiveTab(nullptr);
            ActionRegistry::get().syncAllActions();
        }
    }

    if (_canvas == desktop->getCanvas()) {
        _canvas = nullptr;
    }
}

void SPDesktopWidget::_clearPanels() {
    _selectionChanged.disconnect();
    _styleChanged.disconnect();
    _desktopStyleChanged.disconnect();
    _desktopToolChanged.disconnect();
    _swatchesChanged.disconnect();

    _leftPanel->setDesktop(nullptr);
    _rightPanel->setDesktop(nullptr);
}

void SPDesktopWidget::_updatePanelsForDesktop(SPDesktop* desktop) {
    if (!desktop) {
        _clearPanels();
        _toolbar->setShapeBuilderVisible(false);
        _toolbar->setSinglePathOpsVisible(false);
        _toolbar->setSelection(nullptr);
        _toolbar->setPathOpsVisible(false);
        _toolbar->setMaskOpsVisible(false);
        _toolbar->setShapeBuilderCancelVisible(false);
        _toolbar->setIsolationExitVisible(false);
        _toolbar->setPageToolVisible(false);
        _toolbar->setGridToolVisible(false);
        _canvasFrame->setCurrentCanvas(nullptr, nullptr);
        return;
    }

    // Swap the visible canvas page to the one belonging to this desktop
    if (auto it = _canvasForDesktop.find(desktop); it != _canvasForDesktop.end()) {
        _canvasFrame->setCurrentCanvas(desktop, it->second);
    } else {
        // warning
        g_warning("SPDesktopWidget: Desktop not found in canvas map!");
        _clearPanels();
        _toolbar->setShapeBuilderVisible(false);
        _toolbar->setSinglePathOpsVisible(false);
        _toolbar->setSelection(nullptr);
        _toolbar->setPathOpsVisible(false);
        _toolbar->setMaskOpsVisible(false);
        _toolbar->setShapeBuilderCancelVisible(false);
        _toolbar->setIsolationExitVisible(false);
        _toolbar->setPageToolVisible(false);
        _toolbar->setGridToolVisible(false);
        _canvasFrame->setCurrentCanvas(nullptr, nullptr);
        return;
    }

    // Delegate panel content updates to the panel classes
    _leftPanel->setDesktop(desktop);
    _rightPanel->setDesktop(desktop);

    _swatchesChanged = desktop->getDocument()->connectStyleSheetChanged([this] { _refreshDocumentSwatches(); });
    _refreshDocumentSwatches();

    _selectionChanged = desktop->getSelection()->connectChanged([this](Linea::Selection* sel) {
        _leftPanel->updateSelectionFromDesktop();
        _updateBothPanels();
        _toolbar->setShapeBuilderVisible(Linea::shapeBuilderSupported(sel));
        if (sel && !sel->isEmpty()) {
            _restorePreviousTool();
        }
    });

    _styleChanged = desktop->connectSelectionStyleChanged([this](auto& args) {
        refreshPaintIndicator(_toolbar->paintIndicator(), _colorPalette, _desktop, args.presentation);
    });

    _desktopStyleChanged = desktop->connectDesktopStyleChanged(
        [this](auto css) { updatePaintIndicator(_toolbar->paintIndicator(), _desktop); });

    _desktopToolChanged = desktop->connectEventContextChanged([this](auto desk, auto tool) {
        // When the tool changes from outside the action system (e.g. double-click
        // on a shape), check the corresponding tool action.
        ActionRegistry::get().syncAllActions();

        updatePaintIndicator(_toolbar->paintIndicator(), _desktop);
    });

    _layerChanged = desktop->layerManager().connectCurrentLayerChanged([this, desktop](SPGroup*) {
        _toolbar->setIsolationExitVisible(Linea::groupIsolationActive(desktop->layerManager()));
    });

    _stateChanged = desktop->stateModel()->signalChanged().connect(
        [this, desktop](const Linea::Props::SelectionState& state, const Linea::Props::SelectionDelta&, unsigned) {
            _toolbar->setSinglePathOpsVisible(Linea::singlePathOperationsSupported(desktop->getSelection()));
            _toolbar->setPathOpsVisible(Linea::pathOperationsSupported(state));
            _toolbar->setMaskOpsVisible(Linea::maskOperationsSupported(state));
            _toolbar->setShapeBuilderCancelVisible(Linea::shapeBuilderActive(state));
        });

    _updateBothPanels();
    _toolbar->setShapeBuilderVisible(Linea::shapeBuilderSupported(desktop->getSelection()));
    _toolbar->setSinglePathOpsVisible(Linea::singlePathOperationsSupported(desktop->getSelection()));
    _toolbar->setSelection(desktop->getSelection());
    _toolbar->setPathOpsVisible(Linea::pathOperationsSupported(desktop->stateModel()->state()));
    _toolbar->setMaskOpsVisible(Linea::maskOperationsSupported(desktop->stateModel()->state()));
    _toolbar->setShapeBuilderCancelVisible(Linea::shapeBuilderActive(desktop->stateModel()->state()));
    _toolbar->setIsolationExitVisible(Linea::groupIsolationActive(desktop->layerManager()));
    refreshPaintIndicator(_toolbar->paintIndicator(), _colorPalette, desktop,
                          Linea::query_style_properties(desktop->getSelection()->items()));
}

void SPDesktopWidget::_updateBothPanels() {
    bool docked = _overlayLayout->panelMode(_rightPanel) == OverlayLayout::Mode::Docked;
    bool has_selection = _desktop && _desktop->getSelection() && !_desktop->getSelection()->isEmpty();
    bool virtual_selected = _leftPanel->objectTreeView()->selectedVirtualNode() != VirtualNodeType::None;
    bool collapse = !docked && !has_selection && !virtual_selected;

    _rightPanel->setCollapsed(collapse);
    _leftPanel->setCollapsed(!docked);
    _toolbar->setPageToolVisible(_leftPanel->objectTreeView()->selectedVirtualNode() == VirtualNodeType::Pages);
    _toolbar->setGridToolVisible(_leftPanel->objectTreeView()->selectedVirtualNode() == VirtualNodeType::Grids);
}

void SPDesktopWidget::_switchToVirtualTool(const std::string& tool) {
    if (!_desktop || _desktop->getActiveTool() == tool) return;

    if (_virtualTool.empty()) {
        _pagesPreviousTool = _desktop->getActiveTool();
    }
    _virtualTool = tool;
    _desktop->setTool(tool);
}

void SPDesktopWidget::_restorePreviousTool() {
    if (!_desktop || _virtualTool.empty()) return;

    if (_desktop->getActiveTool() != _virtualTool) {
        _virtualTool.clear();
        return;
    }
    _desktop->setTool(_pagesPreviousTool);
    _virtualTool.clear();
    _pagesPreviousTool.clear();
}

void SPDesktopWidget::switchDesktop(SPDesktop* desktop) {
    if (!desktop || desktop == _desktop) return;
    if (std::find(_desktops.begin(), _desktops.end(), desktop) == _desktops.end()) return;

    _restorePreviousTool();

    _desktop = desktop;
    _homeDesktopIndex = -1;
    updateEmptyStateVisibility();

    // Sync tab strip selection
    if (auto tab = _tabForDesktop(desktop)) {
        _tabStrip->selectTab(*tab);
    }

    if (_window) _window->setActiveTab(desktop);

    _updatePanelsForDesktop(desktop);

    // Stateful Gio actions are not covered by ActionRegistry; sync them
    // with the new desktop's canvas state.
    if (_window) {
        if (auto action = std::dynamic_pointer_cast<Gio::SimpleAction>(_window->lookup_action("canvas-color-mode"))) {
            action->set_state(
                Glib::Variant<bool>::create(_desktop->getCanvas()->get_color_mode() == Linea::ColorMode::GRAYSCALE));
        }
        if (auto action = std::dynamic_pointer_cast<Gio::SimpleAction>(_window->lookup_action("canvas-split-mode"))) {
            action->set_state(Glib::Variant<int>::create((int)_desktop->getCanvas()->get_split_mode()));
        }
        if (auto action = std::dynamic_pointer_cast<Gio::SimpleAction>(_window->lookup_action("canvas-color-manage"))) {
            action->set_state(Glib::Variant<bool>::create(_desktop->getCanvas()->get_cms_active()));
        }
    }

    // All stateful actions are re-evaluated via syncAllActions
    // since the entire desktop context changed.
    ActionRegistry::get().syncAllActions();

    // Ensure paint indicator reflects the new desktop's current tool style
    updatePaintIndicator(_toolbar->paintIndicator(), _desktop);

    // Subscribe to document replacement on this desktop so all panels receive
    // setDocument(newDoc) automatically when the same desktop changes its document.
    _docReplacedConns[desktop] = desktop->connectDocumentReplaced([this, desktop](SPDesktop*, SPDocument* newDoc) {
        if (desktop == _desktop) _updatePanelsForDesktop(desktop);
        // Re-connect title-relevant signals to the new document and refresh
        connectDocumentTitleSignals(desktop, newDoc);
        refreshDocumentTitle(desktop);
    });

    // If the desktop is destroyed while it is the active one, clear the UI
    // before any dangling pointer can be accessed.
    _desktopDestroyConns[desktop] = desktop->connectDestroy([this, desktop](SPDesktop*) {
        if (desktop == _desktop) _clearPanels();
    });

    // TODO: refresh all panels, they are stale
}

void SPDesktopWidget::advanceTab(int by) {
    if (_desktops.empty()) return;

    // Ctrl-Tab escapes the home state by returning to the document that was active when it was shown
    if (!_desktop && !_desktops.empty()) {
        _leaveHomePage();
        return;
    }

    auto it = std::find(_desktops.begin(), _desktops.end(), _desktop);
    if (it == _desktops.end()) return;

    int current = static_cast<int>(std::distance(_desktops.begin(), it));
    int next = (current + by) % static_cast<int>(_desktops.size());
    if (next < 0) next += static_cast<int>(_desktops.size());

    switchDesktop(_desktops[next]);
}

// Window presentation
void SPDesktopWidget::presentWindow() {
    if (_window) {
        _window->show();
        _window->raise();
        _window->activateWindow();
    }
}

void SPDesktopWidget::setWindowTransient(QWidget& window, int transient_policy) {
    // TODO: Implement transient window handling for Qt
    (void)window;
    (void)transient_policy;
}

// Messages and dialogs
void SPDesktopWidget::setMessage(Linea::MessageType type, const char* message) {
    // TODO: Implement message display in status bar
    (void)type;
    (void)message;
}

void SPDesktopWidget::showInfoDialog(const Glib::ustring& message) {
    QMessageBox::information(this, "Linea", QString::fromUtf8(message.c_str()));
}

bool SPDesktopWidget::warnDialog(const Glib::ustring& text) {
    auto result =
        QMessageBox::warning(this, "Linea", QString::fromUtf8(text.c_str()), QMessageBox::Ok | QMessageBox::Cancel);
    return result == QMessageBox::Ok;
}

// Notifications
void SPDesktopWidget::showInfo(const QString& operation, const QString& msg) {
    _notificationBar->setSeverity("info");
    _notificationBar->setText(operation, msg);
    _notificationBar->setIcon(QIcon(":/icons/warning-white"));
    _notificationBar->showBar();
}

void SPDesktopWidget::showError(const QString& operation, const QString& filename, const QString& msg) {
    _notificationBar->setSeverity("error");
    auto title = filename.isEmpty() ? tr("<b>%1</b>").arg(operation.toHtmlEscaped())
                                    : tr("<b>%1 “%2”</b>").arg(operation.toHtmlEscaped()).arg(filename.toHtmlEscaped());
    _notificationBar->setText(title, msg);
    _notificationBar->setIcon(QIcon(":/icons/warning-white"));
    _notificationBar->showBar();
}

void SPDesktopWidget::showError(const QString& operation, const QString& msg) {
    showError(operation, {}, msg);
}

// Coordinate status
void SPDesktopWidget::viewSetPosition(Geom::Point p) {
    // TODO: Implement position display update
    (void)p;
}

void SPDesktopWidget::setCoordinateStatus(Geom::Point p) {
    // TODO: Implement coordinate status update
    (void)p;
}

void SPDesktopWidget::updateZoom(double zoom) {
    // update zoom status in the UI
    _rightPanel->updateZoom(zoom);
}

void SPDesktopWidget::updateRotation(double angle) {
    // update rotation status in the UI
    _rightPanel->updateRotation(angle);
}

void SPDesktopWidget::toggleScrollbars() {
    // TODO: Implement scrollbar visibility toggle
}

void SPDesktopWidget::updatePanelMargins() {
    const bool rulers = _rulersShown();
    const int extra = rulers ? _canvasFrame->rulerSize() : 0;
    constexpr int margin = PANEL_MARGIN;
    auto topMargin = dialogsDocked() ? extra : margin + extra;
    // Base margins: {left, right, top, bottom} — add ruler to top
    _overlayLayout->setPanelMargins(_leftPanel, {margin + extra, 0, margin + extra, margin});
    _overlayLayout->setPanelMargins(_rightPanel, {0, margin, margin + extra, margin});
    _overlayLayout->setPanelMargins(_toolbar, {0, 0, topMargin, 0}, false);
    // The welcome page is a docked Center panel, already starting below the
    // tab strip; rulers are hidden while it is visible, so no extra margin.
    _overlayLayout->setPanelMargins(_welcomePage, {margin, margin, margin, margin});
    _overlayLayout->updatePanelGeometry();
}

void SPDesktopWidget::toggleRulers() {
    _canvasFrame->setRulersVisible(!_canvasFrame->rulersVisible());
    // Re-apply dock state so toolbar mode is updated (floating when rulers visible)
    dockPanels(dialogsDocked());
}

bool SPDesktopWidget::rulersVisible() const {
    return _canvasFrame->rulersVisible();
}

void SPDesktopWidget::updateRulers() {
    _canvasFrame->updateRulers();
}

bool SPDesktopWidget::dialogsVisible() const {
    return dialogsDocked();
}

void SPDesktopWidget::toggleDialogs() {
    dockPanels(!dialogsDocked());
}

void SPDesktopWidget::_leaveHomePage() {
    // Restore the document that was active when the home page was shown
    // (clamped in case tabs were closed meanwhile).
    if (_desktop || _desktops.empty()) return;

    int idx = _homeDesktopIndex;
    if (idx < 0 || idx >= static_cast<int>(_desktops.size())) {
        idx = 0;
    }
    switchDesktop(_desktops[idx]);
}

void SPDesktopWidget::toggleHomePage() {
    if (!_desktop) {
        _leaveHomePage();
        return;
    }

    // Mirror switchDesktop()'s ordering, deselecting rather than selecting:
    // the document stays open and its tab remains for switching back.
    _restorePreviousTool();

    auto it = std::find(_desktops.begin(), _desktops.end(), _desktop);
    _homeDesktopIndex = static_cast<int>(std::distance(_desktops.begin(), it));

    _desktop = nullptr;
    _updatePanelsForDesktop(nullptr);
    updateEmptyStateVisibility();

    if (_window) _window->setActiveTab(nullptr);

    ActionRegistry::get().syncAllActions();
}

void SPDesktopWidget::dockPanels(bool dock) {
    auto mode = dock ? OverlayLayout::Mode::Docked : OverlayLayout::Mode::Floating;
    _overlayLayout->setPanelMode(_leftPanel, mode);
    _overlayLayout->setPanelMode(_rightPanel, mode);
    // Toolbar is always floating when rulers or tabstrip are visible
    _overlayLayout->setPanelMode(_toolbar, toolbarPanelMode());
    _overlayLayout->activate();
    _leftPanel->setRounded(!dock);
    _rightPanel->setRounded(!dock);
    _leftPanel->setDocked(dock);
    _rightPanel->setDocked(dock);
    _toolbar->setRounded(!dock);
    _toolbar->setStretch(dock);
    _colorPalettePanel->setVisible(dock && _colorPaletteVisible);
    updatePanelMargins();
    _updateBothPanels();
}

// Focus
void SPDesktopWidget::onFocus(bool has_focus) {
    // TODO: Implement focus handling
    (void)has_focus;
}

bool SPDesktopWidget::dialogsDocked() const {
    return _overlayLayout->panelMode(_leftPanel) == OverlayLayout::Mode::Docked;
}

// Push the document's swatches into the swatch strip.
void SPDesktopWidget::_refreshDocumentSwatches() {
    auto doc = _desktop ? _desktop->getDocument() : nullptr;
    std::vector<Linea::Swatch> swatches;
    if (doc) {
        swatches.reserve(doc->swatches().size());
        for (const auto& swatch : doc->swatches()) {
            swatches.push_back(swatch);
        }
    }
    _colorPalette->setSwatchColors(std::move(swatches));
}

void SPDesktopWidget::_applyPalette(int index) {
    const auto& palettes = Linea::UI::Dialog::GlobalPalettes::get().palettes();
    if (index < 0 || index >= static_cast<int>(palettes.size())) return;

    _colorPalette->setPaletteData(palettes[index]);
}

void SPDesktopWidget::_applyTileSize(Linea::UI::ColorPaletteOptions::TileSize size) {
    // Preserve the current number of columns across the tile size change
    // by resizing the panel to fit the same column count at the new pitch.
    int columns = _colorPalette->columnsForWidth(_colorPalettePanel->width());
    _colorPalette->setTileSize(tileSizePixels(size));
    _colorPalettePanel->updateButtonMargin();
    _colorPalettePanel->setMinimumWidth(_colorPalette->widthForColumns(1));
    _colorPalettePanel->setMaximumWidth(_colorPalette->widthForColumns(8));
    int newWidth = _colorPalette->widthForColumns(std::max(1, columns));
    _colorPalettePanel->resize(newWidth, _colorPalettePanel->height());
    _overlayLayout->updatePanelGeometry();
}

void SPDesktopWidget::saveSettings() {
    if (!_settings) return;

    _settings->beginGroup("DesktopWidget");
    _leftPanel->saveSettings(*_settings);
    _rightPanel->saveSettings(*_settings);
    _settings->setValue("colorPaletteWidth", _colorPalettePanel->width());
    _settings->setValue("consolePanelSize", _consolePanel->size());
    _settings->setValue("colorPaletteVisible", _colorPaletteVisible);
    // _settings->setValue("showDialogIndex", _rightPanel->switchWidget()->currentIndex());
    _settings->setValue("dockedDialogs", dialogsDocked());
    _settings->setValue("rulersVisible", _canvasFrame->rulersVisible());

    // Color palette options
    auto options = _colorPalettePanel->options();
    const auto& palettes = Linea::UI::Dialog::GlobalPalettes::get().palettes();
    int palIndex = options->selectedPaletteIndex();
    if (palIndex >= 0 && palIndex < static_cast<int>(palettes.size())) {
        _settings->setValue("colorPaletteId", QString::fromStdString(palettes[palIndex].id.raw()));
    }
    _settings->setValue("colorPaletteTileSize", static_cast<int>(options->tileSize()));

    _settings->setValue("toggleSvgTree", xmlTreeShown());
    _settings->setValue("objectTreeLayersOnly", objectTreeLayersOnly());

    _settings->endGroup();
    _settings->sync();
}

void SPDesktopWidget::restoreSettings() {
    _settings->beginGroup("DesktopWidget");
    _leftPanel->restoreSettings(*_settings);
    _rightPanel->restoreSettings(*_settings);
    int colorPaletteWidth = _settings->value("colorPaletteWidth", _colorPalette->widthForColumns(1)).toInt();
    const QSize consoleSize = _settings->value("consolePanelSize", QSize(600, 60)).toSize();
    _colorPaletteVisible = _settings->value("colorPaletteVisible", true).toBool();
    bool toggleSvgTree = _settings->value("toggleSvgTree", false).toBool();
    bool layersOnly = _settings->value("objectTreeLayersOnly", false).toBool();
    // int showDialog = _settings->value("showDialogIndex", 0).toInt();
    bool dockedDialogs = _settings->value("dockedDialogs", false).toBool();
    bool rulersVisible = _settings->value("rulersVisible", true).toBool();
    QString paletteId = _settings->value("colorPaletteId").toString();
    int tileSizeIndex =
        _settings->value("colorPaletteTileSize", static_cast<int>(ColorPaletteOptions::TileSize::Medium)).toInt();
    _settings->endGroup();

    _colorPalettePanel->resize(colorPaletteWidth, _colorPalettePanel->height());
    _consolePanel->resize(consoleSize); // snapped to the character grid on show

    _overlayLayout->updatePanelGeometry();

    _canvasFrame->setRulersVisible(rulersVisible);
    dockPanels(dockedDialogs);

    _leftPanel->showXmlTree(toggleSvgTree);
    _leftPanel->objectTreeView()->setShowLayersOnly(layersOnly);
    ActionRegistry::get().syncAction("object-tree-toggle-layers-only");
    // _rightPanel->switchWidget()->setCurrentIndex(showDialog);

    // Restore color palette selection and tile size. We set the options widget
    // state for UI consistency and apply directly to the palette widget, since
    // signals may not fire when the value is unchanged from the default.
    auto options = _colorPalettePanel->options();
    const auto& palettes = Linea::UI::Dialog::GlobalPalettes::get().palettes();
    int palIndex = 0; // default to first palette
    if (!paletteId.isEmpty()) {
        const auto id = paletteId.toStdString();
        for (int i = 0; i < static_cast<int>(palettes.size()); ++i) {
            if (palettes[i].id.raw() == id) {
                palIndex = i;
                break;
            }
        }
    }
    if (!palettes.empty()) {
        options->setSelectedPaletteIndex(palIndex);
        _applyPalette(palIndex);
    }
    auto tileSize = static_cast<ColorPaletteOptions::TileSize>(tileSizeIndex);
    options->setTileSize(tileSize);
    _applyTileSize(tileSize);
}

void SPDesktopWidget::toggleColorPalette() {
    _colorPaletteVisible = !_colorPaletteVisible;
    _colorPalettePanel->setVisible(dialogsDocked() && _colorPaletteVisible);
    _overlayLayout->invalidate();
    _overlayLayout->activate();
}

void SPDesktopWidget::toggleXmlTree() {
    if (!_leftPanel) return;

    _leftPanel->showXmlTree(!xmlTreeShown());
}

bool SPDesktopWidget::xmlTreeShown() const {
    return _leftPanel && _leftPanel->xmlTreeShown();
}

void SPDesktopWidget::selectVirtualNode(VirtualNodeType type) {
    if (!_leftPanel) return;

    _leftPanel->objectTreeView()->selectVirtualNode(type);
}

void SPDesktopWidget::toggleObjectTreeExpansion() {
    if (!_leftPanel) return;

    _leftPanel->objectTreeView()->toggleExpansion();
}

bool SPDesktopWidget::objectTreeAnyExpanded() const {
    return _leftPanel && _leftPanel->objectTreeView()->anyExpanded();
}

void SPDesktopWidget::toggleObjectTreeLayersOnly() {
    if (!_leftPanel) return;

    auto view = _leftPanel->objectTreeView();
    view->setShowLayersOnly(!view->showLayersOnly());
}

bool SPDesktopWidget::objectTreeLayersOnly() const {
    return _leftPanel && _leftPanel->objectTreeView()->showLayersOnly();
}

void SPDesktopWidget::toggleConsolePanel() {
    if (!_consolePanel) return;

    if (_consolePanel->isVisible()) {
        _consolePanel->hide();
    } else {
        _consolePanel->show();
        _consolePanel->raise();
        _consolePanel->console()->setFocus();
    }
}

bool SPDesktopWidget::isConsolePanelVisible() const {
    return _consolePanel && _consolePanel->isVisible();
}

void SPDesktopWidget::dragEnterEvent(QDragEnterEvent* event) {
    if (event->mimeData()->hasUrls() || event->mimeData()->hasFormat("application/x-inkscape-symbol")) {
        event->acceptProposedAction();
    } else {
        QWidget::dragEnterEvent(event);
    }
}

void SPDesktopWidget::dropEvent(QDropEvent* event) {
    const auto mime = event->mimeData();
    const auto is_symbol = mime->hasFormat("application/x-inkscape-symbol");
    if (!mime->hasUrls() && !is_symbol) {
        QWidget::dropEvent(event);
        return;
    }

    std::vector<std::string> paths;
    for (const auto& url : mime->urls()) {
        if (!url.isLocalFile()) continue;
        paths.push_back(url.toLocalFile().toStdString());
    }

    // Welcome page is up (no desktop): open dropped files as documents
    // instead of inserting them at a drop point.
    if (!paths.empty() && !_desktop) {
        for (const auto& path : paths) {
            LINEA_APP.openDocument(Gio::File::create_for_path(path));
        }
        event->acceptProposedAction();
        return;
    }

    auto canvas = _desktop ? _desktop->getCanvas() : nullptr;
    if (!canvas) {
        event->ignore();
        return;
    }

    const QPointF canvas_pos_f = canvas->mapFromGlobal(mapToGlobal(event->position().toPoint()));
    const Geom::Point canvas_pos(canvas_pos_f.x(), canvas_pos_f.y());
    const auto world_pos = canvas->canvas_to_world(canvas_pos);
    const Geom::Point dt_pos = _desktop->w2d(world_pos);

    if (is_symbol) {
        const auto payload = mime->data("application/x-inkscape-symbol");
        QDataStream stream(payload);
        QString symbol_id;
        QString symbol_key;
        stream >> symbol_id >> symbol_key;
        if (stream.status() != QDataStream::Ok || symbol_id.isEmpty() || symbol_key.isEmpty()) {
            event->ignore();
            return;
        }

        Linea::UI::ClipboardManager::get()->insertSymbol(_desktop, dt_pos, false);
        Linea::DocumentUndo::done(_desktop->getDocument(), RC_("Undo", "Drop Symbol"), "");
        event->acceptProposedAction();
        return;
    }

    if (paths.empty() || !ink_drop_files(_desktop, paths, dt_pos)) {
        event->ignore();
    } else {
        event->acceptProposedAction();
    }
}

bool SPDesktopWidget::eventFilter(QObject* watched, QEvent* event) {
    // Esc release dismisses the notification bar while it is up. The event is
    // never consumed — it still reaches the canvas/tools, which use Esc for
    // cancel/deselect.
    if (event->type() == QEvent::KeyRelease) {
        auto key = static_cast<QKeyEvent*>(event);
        if (key->key() == Qt::Key_Escape && !key->isAutoRepeat()) {
            auto target = qobject_cast<QWidget*>(watched);
            if (target && target->window() == window() && _notificationBar->isVisible()) {
                _notificationBar->fadeOut();
            }
        }
    }
    return QWidget::eventFilter(watched, event);
}

// Intended ruler visibility: the stored preference plus whether a desktop is active.
// CanvasFrame's own rulersShown() lags one step behind during desktop transitions,
// so margin math must not use it.
bool SPDesktopWidget::_rulersShown() const {
    return _canvasFrame->rulersVisible() && _desktop != nullptr;
}

// The toolbar floats whenever rulers or the tab strip take space at the top
// of the canvas, so its floating-only margins can clear them; docked panels
// have no margins (OverlayLayout) and would be laid out over the ruler.
Linea::UI::OverlayLayout::Mode SPDesktopWidget::toolbarPanelMode() const {
    const bool overlap = _rulersShown() || _tabStrip->isVisible();
    return overlap || !dialogsDocked() ? Linea::UI::OverlayLayout::Mode::Floating
                                       : Linea::UI::OverlayLayout::Mode::Docked;
}

} // namespace Linea::UI
