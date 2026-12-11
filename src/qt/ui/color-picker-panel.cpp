// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * ColorPickerPanel implementation.
 */

#include "color-picker-panel.h"

#include <QApplication>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QMenu>
#include <QToolButton>
#include <QSpacerItem>
#include <QVBoxLayout>
#include <glibmm/ustring.h>

#include "ui_color-picker-panel.h"

#include "color-clipboard-menu.h"
#include "color-entry.h"
#include "color-page.h"
#include "color-plate.h"
#include "color-preview.h"
#include "preferences.h"
#include "recent-colors.h"
#include "recent-colors-widget.h"

#include "colors/color.h"
#include "colors/manager.h"
#include "colors/spaces/base.h"
#include "desktop.h"
#include "document.h"
#include "inkscape.h"
#include "qt/util/surface-format.h"
#include "ui/cursor-utils.h"
#include "ui/tools/dropper-tool.h"
#include "ui/tools/tool-base.h"

namespace Linea::UI {

using namespace Inkscape::Colors;

std::unique_ptr<ColorPickerPanel> ColorPickerPanel::create(
    Space::Type space, bool show_plate,
    std::shared_ptr<ColorHolder> color, QWidget* parent)
{
    return std::unique_ptr<ColorPickerPanel>(
        new ColorPickerPanel(space, show_plate, std::move(color), parent));
}

ColorPickerPanel::ColorPickerPanel(
    Space::Type space, bool show_plate,
    std::shared_ptr<ColorHolder> color, QWidget* parent)
    : QWidget(parent)
    , _ui(std::make_unique<Ui::ColorPickerPanel>())
    , _spaceType(space)
    , _colorSet(std::move(color))
{
    _ui->setupUi(this);

    buildBottomBar();
    createColorPage(space, show_plate ? ColorPlate::plateTypeFor(space) : ColorPlateType::None);
    // the space may not have a plate shape — track the effective state
    _showPlate = _plate != nullptr;

    _colorChanged = _colorSet->signal_changed.connect([this]() { updateColor(); });

    // title-row toggle flips the plate between its space's shape and hidden
    connect(_ui->plateToggleBtn, &QToolButton::clicked, this, [this] { setPlateVisible(!_showPlate); });

    // both strips share the click path: flat colors push into the picker
    // directly; a swatch goes out on flatColorClicked for the host to apply
    // as a var() reference — the holder cannot carry one
    for (auto strip : {_ui->recentColors, _ui->swatchColors}) {
        connect(strip, &RecentColorsWidget::cellClicked, this,
                [this](const FlatColor& entry, Qt::KeyboardModifiers, Qt::MouseButtons) {
                    onFlatColorClicked(entry);
                });
    }
}

ColorPickerPanel::~ColorPickerPanel() { cancelPick(); }

void ColorPickerPanel::buildBottomBar() {
    // eye dropper button
    // connect(_ui->dropperBtn, &QPushButton::clicked, [this]() { pickColor(); });

    // color swatch and hex entry live in the .ui file; only the color holder
    // wiring needs code
    _ui->swatch->setStyle(ColorPreview::Outlined);
    // sharp right corners: the swatch is butt-joined to the entry frame
    _ui->swatch->setFlatEdges(Qt::RightEdge);
    // _ui->swatch->setFrame(true);
    _ui->swatch->setCheckerboardTileSize(4);
    _ui->swatch->setCursor(Qt::PointingHandCursor);
    // _ui->swatch->setToolTip(tr("Click for copy/paste options"));
    _ui->swatch->setShowPipette(true);
    connect(_ui->swatch, &ColorPreview::clicked, this, [this] {
        pickColor();
    });

    _swatchMenu = createColorClipboardMenu(_colorSet, [this] { return _spaceType; }, this, _ui->hexEdit);
    connect(_ui->optionsBtn, &QToolButton::clicked, this, [this] {
        // popup anchored under the button, aligned to its right edge
        const QPoint br = _ui->optionsBtn->mapToGlobal(_ui->optionsBtn->rect().bottomRight());
        _swatchMenu->popup(br - QPoint(_swatchMenu->sizeHint().width(), 0));
    });

    // out-of-gamut warning badge on the swatch; connect before setColorHolder
    // so an already-out-of-gamut color in the holder isn't missed
    _ui->hexEdit->outOfGamutSignal().connect([this](const std::string& msg) {
        _ui->swatch->setWarning(!msg.empty());
        _ui->swatch->setToolTip(msg.empty() ? tr("") : QString::fromStdString(msg));
    });

    _ui->hexEdit->setColorHolder(_colorSet);

    // color space selector — a push button with a popup menu
    _spacesMenu = std::make_unique<QMenu>(this);
    QAction* current = nullptr;
    for (auto&& meta : Inkscape::Colors::Manager::get().spaces(Space::Traits::Picker)) {
        auto type = meta->getType();
        auto text = QString::fromStdString(meta->getShortName());
        auto icon = QIcon(QString(":/icons/%1").arg(QString::fromStdString(meta->getIcon())));
        auto action = _spacesMenu->addAction(icon, text);
        action->setCheckable(true);
        action->setData(static_cast<int>(type));
        if (type == _spaceType) current = action;
        connect(action, &QAction::triggered, [this, type]() {
            if (type == Space::Type::NONE) return;
            setPickerType(type);
            _colorSpaceChanged.emit(type);
            Q_EMIT colorSpaceChangedQt(static_cast<int>(type));
        });
    }
    if (current) {
        current->setChecked(true);
    }
}

void ColorPickerPanel::createColorPage(Space::Type type, ColorPlateType plateType) {
    auto space = Inkscape::Colors::Manager::get().find(type);

    auto allChannels = plateType == ColorPlateType::None;
    _page = new ColorPage(space, _colorSet, this, ColorPage::ChannelLayout::Segments, allChannels);
    _page->setSpaceMenu(_spacesMenu.get());
    _ui->hexEdit->setDisplaySpace(type);

    int topMargin = 0;
    // insert below the title bar, which stays on top when shown
    int index = _ui->mainLayout->indexOf(_ui->titleBar) + 1;
    // color plate widget — owned by the layout once inserted
    if (plateType != ColorPlateType::None) {
        const auto gamut = get_plate_gamut_preference();
        _plate = _page->createColorPlate(type, plateType, gamut);
        topMargin = 3;
    }
    if (_plate) {
        // plates need a little breathing room at the top; pages don't
        _topGap = new QSpacerItem(0, topMargin, QSizePolicy::Minimum, QSizePolicy::Fixed);
        _ui->mainLayout->insertItem(index++, _topGap);
        _ui->mainLayout->insertWidget(index++, _plate); // plate goes above the page
    } else {
        // without a plate the page still wants a few pixels of top margin
        _topGap = new QSpacerItem(0, 4, QSizePolicy::Minimum, QSizePolicy::Fixed);
        _ui->mainLayout->insertItem(index++, _topGap);
    }

    _ui->mainLayout->insertWidget(index, _page);

    syncPlateToggle();
    updateColor();
}

void ColorPickerPanel::removeWidgets() {
    if (_topGap) {
        _ui->mainLayout->removeItem(_topGap);
        delete _topGap;
        _topGap = nullptr;
    }
    // Remove plate widget from layout first (it's a child of _page, deleted with it)
    if (_plate) {
        _ui->mainLayout->removeWidget(_plate);
        delete _plate; // reparented to panel by insertWidget, must delete explicitly
        _plate = nullptr;
    }
    if (_page) {
        _ui->mainLayout->removeWidget(_page);
        delete _page;
        _page = nullptr;
    }
}

void ColorPickerPanel::updateColor() {
    if (!_colorSet || _colorSet->isEmpty()) return;

    auto color = _colorSet->getOrDefault();
    _ui->swatch->setRgba32(color.toRGBA());
    if (_plate) _plate->setColor(color);
}

void ColorPickerPanel::switchPage(Space::Type space, bool show_plate) {
    // each space configures a single plate shape — resolve it here so a
    // stale preference can't ask for a shape the space doesn't have
    const auto plateType = show_plate ? ColorPlate::plateTypeFor(space) : ColorPlateType::None;
    removeWidgets();
    _spaceType = space;
    _showPlate = plateType != ColorPlateType::None;
    createColorPage(space, plateType);
    _ui->spacer->changeSize(0, 0, QSizePolicy::Minimum, _showPlate ? QSizePolicy::Minimum : QSizePolicy::Expanding);
}

void ColorPickerPanel::setDesktop(SPDesktop* desktop) {
    _desktop = desktop;
    if (_showRecent || _showSwatches) {
        bindStrips();
    }
}

void ColorPickerPanel::setColor(const Inkscape::Colors::Color& color) {
    _colorSet->set(color);
}

// the title and the plate toggle are one header row — they hide/show together
void ColorPickerPanel::setTitle(const QString& title) {
    _ui->titleLabel->setText(title);
    _ui->titleBar->setVisible(!title.isEmpty());
}

void ColorPickerPanel::setDropperVisible(bool show) {
    if (_dropper == show) return;

    _dropper = show;
    _ui->swatch->setShowPipette(show);
    _ui->swatch->setCursor(show ? Qt::PointingHandCursor : Qt::ArrowCursor);
    if (!show) {
        cancelPick();
    }
}

void ColorPickerPanel::showRecentColors(bool show) {
    if (show == _showRecent) return;

    _showRecent = show;
    if (show) {
        bindStrips();
    } else {
        _recentChanged.disconnect();
        _recentColors = nullptr;
        setRecentVisible(false);
        if (!_showSwatches) {
            _docReplaced.disconnect();
        }
    }
}

void ColorPickerPanel::showSwatches(bool show) {
    if (show == _showSwatches) return;

    _showSwatches = show;
    if (show) {
        bindStrips();
    } else {
        _swatchesChanged.disconnect();
        _ui->swatchColors->setEntries({});
        setSwatchVisible(false);
        if (!_showRecent) {
            _docReplaced.disconnect();
        }
    }
}

// (Re)bind document-driven strips to the current document; keeps following
// document replacement on the desktop while any strip is enabled.
void ColorPickerPanel::bindStrips() {
    _docReplaced.disconnect();
    if (_desktop) {
        _docReplaced = _desktop->connectDocumentReplaced(
            [this](SPDesktop*, SPDocument*) { bindStrips(); });
    }
    if (_showRecent) {
        bindRecentColors();
    }
    if (_showSwatches) {
        bindSwatches();
    }
}

void ColorPickerPanel::bindRecentColors() {
    _recentChanged.disconnect();
    _recentColors = nullptr;

    auto document = _desktop ? _desktop->getDocument() : nullptr;
    if (!document) {
        _ui->recentColors->setEntries({});
        setRecentVisible(false);
        return;
    }

    _recentColors = &document->getRecentColors();
    _recentChanged = _recentColors->signal_changed().connect([this] { updateRecentColors(); });
    updateRecentColors();
}

// Swatches live in the document's stylesheet — follow stylesheet changes.
void ColorPickerPanel::bindSwatches() {
    _swatchesChanged.disconnect();

    auto document = _desktop ? _desktop->getDocument() : nullptr;
    if (!document) {
        _ui->swatchColors->setEntries({});
        setSwatchVisible(false);
        return;
    }

    _swatchesChanged = document->connectStyleSheetChanged([this] { updateSwatches(); });
    updateSwatches();
}

void ColorPickerPanel::updateRecentColors() {
    if (!_recentColors) return;

    _ui->recentColors->setEntries(_recentColors->entries());
    // an empty strip is dead vertical space; the enabled flag only arms it
    setRecentVisible(_showRecent && !_ui->recentColors->entries().empty());
}

void ColorPickerPanel::updateSwatches() {
    auto document = _desktop ? _desktop->getDocument() : nullptr;
    if (!document) return;

    std::vector<FlatColor> entries;
    entries.reserve(document->swatches().size());
    for (auto const& swatch : document->swatches()) {
        entries.emplace_back(swatch);
    }
    _ui->swatchColors->setEntries(std::move(entries));
    // an empty strip is dead vertical space; the enabled flag only arms it
    setSwatchVisible(_showSwatches && !_ui->swatchColors->entries().empty());
}

void ColorPickerPanel::setRecentVisible(bool show) {
    _ui->recentLabel->setVisible(show);
    _ui->recentColors->setVisible(show);
}

void ColorPickerPanel::setSwatchVisible(bool show) {
    _ui->swatchLabel->setVisible(show);
    _ui->swatchColors->setVisible(show);
}

void ColorPickerPanel::onFlatColorClicked(const FlatColor& entry) {
    if (auto color = std::get_if<Color>(&entry)) {
        _colorSet->set(*color);
    }
    _flatColorClicked.emit(entry);
}

void ColorPickerPanel::setPickerType(Space::Type type) {
    switchPage(type, _showPlate);
    // keep the menu's checkmark on the current space
    if (_spacesMenu) {
        for (auto action : _spacesMenu->actions()) {
            auto actionType = static_cast<Space::Type>(action->data().toInt());
            action->setChecked(actionType == type);
        }
    }
}

void ColorPickerPanel::setPlateVisible(bool show) {
    if (show == _showPlate) return;

    switchPage(_spaceType, show);
    _plateVisibilityChanged.emit(_showPlate);
}

// reflect the plate state on the title-row toggle; the button is only
// offered when the active space has a plate to show
void ColorPickerPanel::syncPlateToggle() {
    const bool supported = ColorPlate::supports(_spaceType);
    _ui->plateToggleBtn->setVisible(supported);
    if (!supported) return;

    const bool shown = _plate != nullptr;
    _ui->plateToggleBtn->setIcon(QIcon(shown ? ":/icons/section-collapse" : ":/icons/section-expand"));
    _ui->plateToggleBtn->setToolTip(shown ? tr("Hide color plate") : tr("Show color plate"));
}

sigc::signal<void(const FlatColor&)>& ColorPickerPanel::flatColorClicked() {
    return _flatColorClicked;
}

sigc::signal<void(Space::Type)>& ColorPickerPanel::colorSpaceChanged() {
    return _colorSpaceChanged;
}

sigc::signal<void(bool)>& ColorPickerPanel::plateVisibilityChanged() {
    return _plateVisibilityChanged;
}

void ColorPickerPanel::pickColor() {
    if (!_dropper) return;

    // clicking the dropper button again while picking cancels the pick
    if (_colorPicking.connected()) {
        cancelPick();
        return;
    }
    auto desktop = _desktop ? _desktop : SP_ACTIVE_DESKTOP;
    if (!desktop) return;

    // Start a detached "one-click" dropper: the current tool stays active, the desktop routes canvas
    // input to the dropper and discards it after a pick, on cancel, or when the document/desktop goes away.
    auto tool = std::make_unique<Inkscape::UI::Tools::DropperTool>(desktop, true);
    _pickTool = tool.get();
    _colorPicking = tool->onetimepick_signal.connect([this](auto& color) {
        _colorSet->set(color);
        endPick();
    });
    _colorPickingCancel = tool->onetimepick_cancel_signal.connect([this] { endPick(); });
    desktop->setOverlayTool(std::move(tool));

    // pick cursor app-wide while the pick is active; the tool's own canvas
    // cursor is the same fixed dropper icon in pickOnly mode, so nothing is lost
    QApplication::setOverrideCursor(
        Inkscape::load_svg_cursor_qt("dropper-tool.svg", devicePixelRatioF()));
}

void ColorPickerPanel::endPick() {
    // the desktop defers discardOverlayTool until the event is dispatched
    _pickTool = nullptr;
    _colorPicking.disconnect();
    _colorPickingCancel.disconnect();
    QApplication::restoreOverrideCursor();
}

void ColorPickerPanel::cancelPick() {
    // the connection only survives while our dropper is still installed on its desktop
    if (!_colorPicking.connected()) return;
    _pickTool->getDesktop()->discardOverlayTool(_pickTool);
    endPick();
}

bool get_show_plate_preference(const std::string& pref_path_base, bool def) {
    Glib::ustring path(pref_path_base);
    return Inkscape::Preferences::get()->getBool(path + "/show-color-plate", def);
}

void set_show_plate_preference(const std::string& pref_path_base, bool show) {
    Glib::ustring path(pref_path_base);
    Inkscape::Preferences::get()->setBool(path + "/show-color-plate", show);
}

PlateGamut get_plate_gamut_preference() {
    auto prefs = Inkscape::Preferences::get();
    PlateGamut gamut;
    const auto name = prefs->getString("/colorselector/plate/gamut", "p3");
    if (name == "p3") {
        gamut.gamut = Gamut::DisplayP3;
    } else if (name == "rec2020") {
        gamut.gamut = Gamut::Rec2020;
    } // unknown values fall back to sRGB
    gamut.srgb_line = prefs->getBool("/colorselector/plate/srgb-line", true);
    gamut.p3_line = prefs->getBool("/colorselector/plate/p3-line", true);
#ifdef __APPLE__
    // same gate OptGLArea uses (src/ui/widget/optglarea.cpp): a Display P3
    // surface reads raw bytes as P3, so plates must convert their sRGB pixels
    if (displaySurfaceIsP3()) {
        gamut.surface = Gamut::DisplayP3;
    }
#endif
    return gamut;
}

} // namespace Linea::UI
