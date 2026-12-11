// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * RecolorPanel implementation.
 */

#include "recolor-panel.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QStringList>
#include <QTimer>
#include <QToolButton>
#include <algorithm>

#include "color-picker.h"
#include "color-preview.h"
#include "desktop.h"
#include "expander.h"
#include "props/binder.h"
#include "ui_recolor-panel.h"
#include "util/object-modified-tags.h"
#include "widget-utils.h"

namespace Linea::UI {

// Recolor writes go through Inkscape::apply_recolor, not Props::Editor, so
// the panel only needs its own tag to stamp on undo records and recognize
// its echoes in binder updates.
const auto TAG = get_next_object_modified_tag();

namespace {

// Display info for each color-usage kind (mirrors the GTK recolor panel's
// type box).
struct KindInfo {
    const char* icon;
    const char* label;
};

KindInfo kindInfo(Inkscape::ObjectStyleType type) {
    using Inkscape::ObjectStyleType;
    switch (type) {
        case ObjectStyleType::Fill:
            return {"object-fill", QT_TR_NOOP("fill")};
        case ObjectStyleType::Stroke:
            return {"object-stroke", QT_TR_NOOP("stroke")};
        case ObjectStyleType::Mesh:
            return {"paint-gradient-mesh", QT_TR_NOOP("mesh gradient")};
        case ObjectStyleType::Linear:
            return {"paint-gradient-linear", QT_TR_NOOP("linear gradient")};
        case ObjectStyleType::Radial:
            return {"paint-gradient-radial", QT_TR_NOOP("radial gradient")};
        case ObjectStyleType::Pattern:
            return {"paint-pattern", QT_TR_NOOP("pattern")};
        case ObjectStyleType::Marker:
            return {"markers", QT_TR_NOOP("marker")};
        case ObjectStyleType::Mask:
            return {"overlay-mask", QT_TR_NOOP("mask")};
        case ObjectStyleType::Swatch:
            return {"paint-swatch", QT_TR_NOOP("swatch")};
        case ObjectStyleType::None:
            break;
    }
    return {nullptr, nullptr};
}

// Resolved color of a FlatColor for preview display.
Inkscape::Colors::Color resolved(const Linea::FlatColor& paint) {
    if (auto color = std::get_if<Inkscape::Colors::Color>(&paint)) {
        return *color;
    }
    if (auto swatch = std::get_if<Linea::Swatch>(&paint)) {
        return swatch->color();
    }
    return Inkscape::Colors::Color::transparent();
}

// Two paints are the same when they are the same color or the same swatch.
bool samePaint(const Linea::FlatColor& a, const Linea::FlatColor& b) {
    if (a.index() != b.index()) {
        return false;
    }
    if (auto ca = std::get_if<Inkscape::Colors::Color>(&a)) {
        return ca->toRGBA() == std::get<Inkscape::Colors::Color>(b).toRGBA();
    }
    if (auto sa = std::get_if<Linea::Swatch>(&a)) {
        return sa->cssName() == std::get<Linea::Swatch>(b).cssName();
    }
    return true;
}

} // anonymous namespace

RecolorPanel::RecolorPanel(QWidget* parent)
    : QWidget(parent)
    , _ui(std::make_unique<Ui::RecolorPanel>()) {
    _ui->setupUi(this);
    fixColumnToolButtons(this);

    // The scroll bar's gutter is always reserved (ScrollBarAlwaysOn) so its
    // appearance can't resize the rows; the bar itself shows only when the
    // list actually scrolls.
    new ScrollBarAutoHide(_ui->colorsScroll);

    _ui->resetButton->setVisible(false);
    connect(_ui->resetButton, &QToolButton::clicked, this, &RecolorPanel::resetColors);
    setupCollapsibleSection(_ui->recolorExpander, {_ui->colorsSection}, "/recolor-panel/expanded", true);
    // Rows are built lazily: expanding populates the list, collapsing clears it.
    connect(_ui->recolorExpander, &Expander::stateChanged, this, [this](Expander::State) { rebuild(); });
    setVisible(false);
}

RecolorPanel::~RecolorPanel() = default;

void RecolorPanel::bind(Props::Binder& binder) {
    _desktop = binder.editor()->desktop();

    // Rebuild the color list when the selection's composition or identity
    // changes (Field::id catches A -> B swaps that keep the same counts), and
    // when color-bearing properties are edited elsewhere. Changes tagged with
    // our own tag are echoes of our own apply/reset — the rows already
    // show the result, so there is nothing to rebuild.
    auto update = [this](const Props::SelectionState& state, unsigned origin_tags) {
        if (origin_tags & TAG) return;
        rebuild();
    };
    binder.bindField(Props::Field::counts, update);
    binder.bindField(Props::Field::id, update);
    binder.bindField(Props::Field::fill, update);
    binder.bindField(Props::Field::stroke, update);
    binder.bindField(Props::Field::marker_start, update);
    binder.bindField(Props::Field::marker_mid, update);
    binder.bindField(Props::Field::marker_end, update);
}

void RecolorPanel::rebuild() {
    if (_update.pending() || !_desktop) return;

    // Rebuilding deletes the ColorPicker buttons — defer while one of their
    // popups is open so a drag can't pull the button out from under the user.
    if (_openPopups > 0) {
        _rebuildPending = true;
        return;
    }
    _rebuildPending = false;

    auto scoped = _update.block();
    // Freeze paints while rows are torn down and rebuilt — the intermediate
    // states (empty list, partial rows, scroll bar flicker) should never be
    // seen; one repaint shows the final state.
    setUpdatesEnabled(false);
    clearRows();

    setVisible(supportsRecolor());

    if (_ui->recolorExpander->isExpanded()) {
        rebuildExpanded();
    } else {
        rebuildCollapsed();
    }
    // Resolve the queued layout cascade synchronously — deferred
    // LayoutRequests from the row teardown would otherwise drip through the
    // event loop and paint intermediate geometries across several frames.
    settleLayout(_ui->colorsScroll);
    setUpdatesEnabled(true);
}

bool RecolorPanel::supportsRecolor() const {
    // Single visibility truth for collapsed and expanded paths alike
    // (port of the GTK RecolorArtManager::checkSelection).
    return _desktop && Inkscape::selection_supports_recolor(_desktop->getSelection());
}

void RecolorPanel::rebuildCollapsed() {
    // Nothing is collected or populated while collapsed.
    _ui->resetButton->setVisible(false);
}

void RecolorPanel::rebuildExpanded() {
    refreshColors();
    auto entries = Inkscape::recolor_entries(_colors);

    updateResetButton();

    for (int row = 0; row < static_cast<int>(entries.size()); ++row) {
        addColorRow(row, entries[row]);
    }

    // Measure the new rows synchronously — the collapse animation reads the
    // container's sizeHint right after the expander's stateChanged and would
    // otherwise still see the empty size.
    _ui->colorsScroll->resync();
}

void RecolorPanel::refreshColors() {
    // Recollecting reads the already-recolored document; carrying over the
    // previous set's baseline keeps the original colors known to the UI and
    // to the reset action.
    auto fresh = Inkscape::collect_selection_colors(_desktop->getSelection());
    fresh.preserveOriginalColors(_colors);
    _colors = std::move(fresh);
}

void RecolorPanel::clearRows() {
    auto list = _ui->colorsList;
    while (auto item = list->takeAt(0)) {
        delete item->widget();
        delete item;
    }
}

void RecolorPanel::addColorRow(int row, const Inkscape::RecolorEntry& entry) {
    auto container = _ui->colorsContainer;

    // Original color swatch, overlaid with usage badges.
    auto badges = new QWidget(container);
    auto badgeLayout = new QHBoxLayout(badges);
    badgeLayout->setContentsMargins(0, 0, 0, 0);
    badgeLayout->setSpacing(2);

    auto count = new QLabel(QString::number(entry.usage_count), badges);
    auto f = count->font();
    f.setBold(true);
    count->setFont(f);
    badgeLayout->addWidget(count);

    QStringList tooltip;
    auto original_swatch = std::get_if<Linea::Swatch>(&entry.original);
    if (original_swatch) {
        tooltip << tr("Swatch: %1").arg(QString::fromStdString(original_swatch->displayName()))
                << QString::fromStdString(original_swatch->color().toString(false));
    } else {
        tooltip << QString::fromStdString(resolved(entry.original).toString(false));
    }
    for (const auto& [type, n] : entry.kinds) {
        auto info = kindInfo(type);
        if (!info.icon) {
            continue;
        }
        auto icon = new QLabel(badges);
        icon->setPixmap(QIcon(QStringLiteral(":/icons/") + info.icon).pixmap(10, 10));
        badgeLayout->addWidget(icon);
        tooltip << tr("%1 × %2").arg(n).arg(tr(info.label));
    }
    badges->setToolTip(tooltip.join('\n'));

    auto original = new ColorPreview(container, resolved(entry.original).toRGBA());
    original->setStyle(ColorPreview::Outlined);
    // a swatch-colored original gets the swatch corner marker
    if (original_swatch) {
        original->setIndicator(ColorPreview::Swatch);
    }
    original->setFixedHeight(16);
    original->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    original->setToolTip(tooltip.join('\n'));

    auto arrow = new QLabel(QStringLiteral("\u2192"), container);

    // undo is false: apply_recolor records the undo step itself (merged per
    // drag), so the picker must not commit its own per-change step.
    auto button =
        new ColorPicker(_desktop, tr("Recolor"), tr("Pick a replacement color"), resolved(entry.current), false, true,
                        container);
    button->setFixedHeight(22);
    button->setCursor(Qt::PointingHandCursor);
    button->showSwatches(true);
    if (auto swatch = std::get_if<Linea::Swatch>(&entry.current)) {
        button->setToolTip(tr("Swatch: %1").arg(QString::fromStdString(swatch->displayName())));
    }
    button->signalOpenPopup().connect([this]() { ++_openPopups; });
    button->signalClosePopup().connect([this]() {
        if (--_openPopups == 0 && _rebuildPending) {
            // popupHidden fires mid-hide; rebuilding here would delete the
            // picker and its popup while Qt is still hiding it.
            QTimer::singleShot(0, this, [this]() { rebuild(); });
        }
    });
    connect(button, &ColorPicker::colorChanged, this,
            [this, key = entry.key](const Inkscape::Colors::Color& color) { applyColor(key, color); });
    // a swatch applies to the use as a var() reference (the swatch itself is
    // not edited — that is the swatch editor's job)
    button->signalSwatchClicked().connect([this, button, key = entry.key](const Linea::Swatch& swatch) {
        button->setColor(swatch.color());
        button->setToolTip(tr("Swatch: %1").arg(QString::fromStdString(swatch.displayName())));
        applyColor(key, swatch);
    });

    auto grid = _ui->colorsList;
    grid->addWidget(original, row, 1);
    grid->addWidget(badges, row, 2);
    grid->addWidget(arrow, row, 3);
    grid->addWidget(button, row, 4);

    // Show the cells immediately so they count in the container's sizeHint —
    // freshly created children are skipped by the layout until a Show event.
    original->setVisible(true);
    badges->setVisible(true);
    arrow->setVisible(true);
    button->setVisible(true);
}

void RecolorPanel::updateResetButton() {
    // Reset only makes sense once a color has actually been changed. Our own
    // applies/resets suppress the binder echo, so the button is refreshed
    // here rather than by a rebuild.
    auto entries = Inkscape::recolor_entries(_colors);
    _ui->resetButton->setVisible(std::any_of(entries.begin(), entries.end(),
                                             [](const auto& e) { return !samePaint(e.current, e.original); }));
}

void RecolorPanel::applyColor(const Inkscape::PaintKey& key, const Linea::FlatColor& paint) {
    if (_update.pending() || !_desktop) return;

    Inkscape::apply_recolor(_desktop->getDocument(), _colors, key, paint, TAG);
    updateResetButton();
}

void RecolorPanel::resetColors() {
    if (_update.pending() || !_desktop) return;

    Inkscape::reset_recolors(_desktop->getDocument(), _colors, TAG);
    // Echo suppression means no rebuild follows — a reset is a single click,
    // so just rebuild directly (deferred automatically if a popup is open).
    rebuild();
}

} // namespace Linea::UI
