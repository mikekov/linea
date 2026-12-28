// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * RightPanel implementation.
 */

#include "right-panel.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSettings>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWidgetAction>
#include <array>

#include "desktop.h"
#include "display/control/canvas-item-drawing.h"
#include "display/rendermode.h"
#include "export-widget.h"
#include "number-edit.h"
#include "qt/ui/document-properties-panel.h"
#include "qt/ui/extension-gallery.h"
#include "qt/ui/panel-switch.h"
#include "qt/ui/popup-menu.h"
#include "qt/ui/separator.h"
#include "qt/ui/stock-symbol-source.h"
#include "qt/ui/symbols-widget.h"
#include "theme.h"
#include "ui/widget/canvas.h"
#include "ui/widget/toolbar.h"
#include "util/numeric/converters.h"

namespace Linea::UI {

namespace {
constexpr int SIDE_PADDING = 15;
constexpr int SCROLLBAR_PADDING = 10;
} // namespace

RightPanel::RightPanel(QWidget* parent)
    : CollapsiblePanel(parent) {
    setResizableEdge(Qt::LeftEdge);
    setMinimumWidth(SIDE_PADDING + 200 + SCROLLBAR_PADDING);
    _floatingBottomMargin = contentMargins().bottom();

    buildUi();
}

RightPanel::~RightPanel() = default;

void RightPanel::setDocked(bool docked) {
    CollapsiblePanel::setDocked(docked);
    // flush with the window's bottom edge while docked; restore the
    // designer margin when floating again
    const auto m = contentMargins();
    setContentMargins(m.left(), m.top(), m.right(), docked ? 0 : _floatingBottomMargin);
}

void RightPanel::buildUi() {
    // --- Content widgets ---

    _propertiesPanel = new DocumentPropertiesPanel(nullptr, SIDE_PADDING, SCROLLBAR_PADDING);

    auto content = new QWidget();
    auto contentLayout = new QVBoxLayout(content);
    contentLayout->setContentsMargins(0, 0, 0, 0);
    contentLayout->setSpacing(0);

    _panelStack = new QStackedWidget(content);
    _panelStack->addWidget(_propertiesPanel);
    // _panelStack->addWidget(_symbolsWidget);
    _panelStack->setCurrentIndex(0);
    contentLayout->addWidget(_panelStack);

    setContentWidget(content);

    buildHeader();
}

void RightPanel::buildHeader() {
    auto tb = new Toolbar();
    auto margins = tb->margins();
    // align toolbar with panels below
    tb->setMargins(SIDE_PADDING, margins.top(), SCROLLBAR_PADDING, margins.bottom());

    static auto ids = std::to_array({
        "-",
        "canvas-zoom-in",
        "canvas-zoom-out",
        "canvas-zoom-1-1",
        "canvas-zoom-2-1",
        "canvas-zoom-selection",
        "canvas-zoom-drawing",
        "canvas-zoom-page",
        "canvas-zoom-page-width",
        // "-",
        // "canvas-display-mode-toggle",
        // ">"
        // "Pixel preview",
        // "canvas-pixel-preview-toggle",
        // "canvas-pixel-preview-100",
        // "canvas-pixel-preview-200",
        // "<",
        // "-",
        // "view-color-palette",
        // "view-rulers",
        // "view-fullscreen",
    });
    _zoomButton = tb->addMenuButton(ids, "100%");
    _zoomButton->setFixedWidth(68); // how to measure reliably?
    _zoomButton->setToolTip(tr("Zoom options"));

    // Zoom percentage edit field at the top of the zoom popup menu.
    _zoomEdit = new NumberEdit(_zoomButton);
    _zoomEdit->setFactor(100);
    _zoomEdit->setSuffix("%");
    _zoomEdit->setDecimals(0);
    _zoomEdit->setRange(SP_DESKTOP_ZOOM_MIN, SP_DESKTOP_ZOOM_MAX);
    _zoomEdit->setValue(1.0);
    _zoomEdit->setHasFrame(true);
    // _zoomEdit->setIcon("zoom"); - doesn't look great
    auto zoomLabel = new QLabel(tr("Zoom"), _zoomButton->menu());
    zoomLabel->setProperty("class", "panel-label");
    zoomLabel->setContentsMargins(0, 0, 0, 4);
    auto zoomLabelAction = new QWidgetAction(_zoomButton->menu());
    zoomLabelAction->setDefaultWidget(zoomLabel);
    auto zoomWidgetAction = new QWidgetAction(_zoomButton->menu());
    zoomWidgetAction->setDefaultWidget(_zoomEdit);
    _zoomButton->menu()->insertAction(_zoomButton->menu()->actions().first(), zoomWidgetAction);
    _zoomButton->menu()->insertAction(zoomWidgetAction, zoomLabelAction);

    connect(_zoomEdit, &NumberEdit::valueChanged, this, [this](auto zoom) { Q_EMIT zoomChanged(zoom); });

    static auto rotation_ids = std::to_array({
        "-",
        "canvas-rotate-cw",
        "canvas-rotate-ccw",
        "canvas-rotate-reset",
        "-",
        "canvas-flip-horizontal",
        "canvas-flip-vertical",
        "canvas-flip-reset",
        // "canvas-rotate-lock", // not needed now
        "-",
        ">"
        "Pixel preview",
        "canvas-pixel-preview-toggle",
        "canvas-pixel-preview-100",
        "canvas-pixel-preview-200",
        "<",
        "-",
        "canvas-display-mode-toggle",
        "canvas-display-mode-no-filters",
        "canvas-display-mode-enhanced-lines",
        "-",
        "view-color-palette",
        "view-rulers",
        "view-fullscreen",
    });
    _displayButton = tb->addMenuButton(rotation_ids, {});
    _displayButton->setIcon(QIcon(":/icons/display-blank"));
    _displayButton->setToolTip(tr("Canvas display modes and rotation"));
    _rotationEdit = new NumberEdit(_displayButton);
    _rotationEdit->setSuffix("°");
    _rotationEdit->setDecimals(0);
    _rotationEdit->setRange(-179, 180);
    _rotationEdit->setValue(0);
    _rotationEdit->setWrapping(true);
    _rotationEdit->setHasFrame(true);
    auto rotationLabel = new QLabel(tr("Orientation"), _displayButton->menu());
    rotationLabel->setProperty("class", "panel-label");
    rotationLabel->setContentsMargins(0, 0, 0, 4);
    auto rotationLabelAction = new QWidgetAction(_displayButton->menu());
    rotationLabelAction->setDefaultWidget(rotationLabel);

    auto rotationWidgetAction = new QWidgetAction(_displayButton->menu());
    rotationWidgetAction->setDefaultWidget(_rotationEdit);
    _displayButton->menu()->insertAction(_displayButton->menu()->actions().first(), rotationWidgetAction);
    _displayButton->menu()->insertAction(rotationWidgetAction, rotationLabelAction);

    connect(_rotationEdit, &NumberEdit::valueChanged, this,
            [this](auto rotation) { Q_EMIT rotationChanged(rotation); });

    tb->addStretch();

    static auto snap_ids = std::to_array({"simple-snap-bbox", "simple-snap-nodes", "simple-snap-alignment"});
    tb->addSplitMenuButton(snap_ids, "snap-global-toggle");
    tb->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    _toolbar = tb;
    setHeader(tb);
    setHeaderEnabled(_hasDesktop);
}

void RightPanel::setHeaderEnabled(bool enabled) {
    if (_toolbar) {
        _toolbar->setEnabled(enabled);
    }
    if (!enabled && _zoomButton) {
        _zoomButton->setText("-");
    }
}

void RightPanel::setDesktop(SPDesktop* desktop) {
    _displayChangedConnection.disconnect();
    _pixelPreviewConnection.disconnect();
    _desktop = desktop;
    _hasDesktop = desktop != nullptr;
    setHeaderEnabled(_hasDesktop);
    if (!desktop) {
        clear();
        return;
    }
    _propertiesPanel->setSelection(desktop);
    updateZoom(desktop->current_zoom());
    if (auto canvas = desktop->getCanvas()) {
        _displayChangedConnection = canvas->connectDisplayChanged([this] { updateDisplayMode(); });
    }
    if (auto drawing = desktop->getCanvasDrawing()) {
        _pixelPreviewConnection =
            drawing->connect_pixel_preview_changed([this] { updateDisplayMode(); });
    }
    updateDisplayMode();
}

void RightPanel::clear() {
    _displayChangedConnection.disconnect();
    _pixelPreviewConnection.disconnect();
    _desktop = nullptr;
    _hasDesktop = false;
    setHeaderEnabled(false);
    _propertiesPanel->setSelection(nullptr);
    updateDisplayMode();
}

void RightPanel::updateDisplayMode() {
    if (!_displayButton) return;

    QString icon_name = "display-blank";
    if (auto canvas = _desktop ? _desktop->getCanvas() : nullptr) {
        auto drawing = _desktop->getCanvasDrawing();
        if (canvas->renderMode() == Linea::RenderMode::OUTLINE) {
            // Pixel preview has no effect in outline mode, so it is not shown.
            icon_name = "display-outline";
        } else if (drawing && drawing->get_pixel_preview()) {
            icon_name = "display-pixel-perfect";
        } else if (canvas->renderModifiers() & Linea::RenderModifier::NO_FILTERS) {
            icon_name = "display-no-filter";
        } else if (canvas->renderModifiers() & Linea::RenderModifier::VISIBLE_HAIRLINES) {
            icon_name = "display-enhance-stroke";
        }
    }
    _displayButton->setIcon(QIcon(":/icons/" + icon_name));
}

void RightPanel::saveSettings(QSettings& settings) {
    settings.setValue("rightPanelWidth", width());
}

void RightPanel::restoreSettings(QSettings& settings) {
    int w = settings.value("rightPanelWidth", 300).toInt();
    resize(w, height());
}

void RightPanel::updateZoom(double zoom) {
    // update zoom status in the UI
    auto percent = zoom * 100;
    int precision = 0;
    // this might be an overkill... zoom edit box doesn't allow decimal places
    if (percent < 10) {
        precision = 2;
    } else if (percent < 100) {
        precision = 1;
    }
    _zoomButton->setText(" " + Linea::Util::formatTrimmed(percent, precision) + "%");
    if (_zoomEdit) {
        const QSignalBlocker blocker(_zoomEdit);
        _zoomEdit->setValue(zoom);
    }
}

void RightPanel::updateRotation(double angle) {
    // update rotation status in the UI
    const QSignalBlocker blocker(_rotationEdit);
    _rotationEdit->setValue(angle);
}

} // namespace Linea::UI
