// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * Resolution of semantic item highlights to concrete colors.
 */

#include "highlight-colors.h"

#include <glibmm/i18n.h>
#include <QHBoxLayout>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QToolButton>
#include <QWidgetAction>

#include "document-undo.h"
#include "theme.h"
#include "widget-utils.h"

namespace Linea::UI {

using Inkscape::Colors::Color;

const std::vector<HighlightColorEntry>& highlightColorEntries() {
    // Same tags as macOS Finder: red, orange, yellow, green, blue, purple, gray.
    static const std::vector<HighlightColorEntry> entries = {
        // clang-format off
        {ItemHighlight::Red,    N_("Red"),    Color::rgba(0xff6461ff), Color::rgba(0xff7a73ff)},
        {ItemHighlight::Orange, N_("Orange"), Color::rgba(0xff9f2eff), Color::rgba(0xffb340ff)},
        {ItemHighlight::Yellow, N_("Yellow"), Color::rgba(0xffd50aff), Color::rgba(0xffe14dff)},
        {ItemHighlight::Green,  N_("Green"),  Color::rgba(0x4bc94fff), Color::rgba(0x63d667ff)},
        {ItemHighlight::Blue,   N_("Blue"),   Color::rgba(0x409cffff), Color::rgba(0x64b0ffff)},
        {ItemHighlight::Purple, N_("Purple"), Color::rgba(0xc86fc9ff), Color::rgba(0xd783d8ff)},
        {ItemHighlight::Gray,   N_("Gray"),   Color::rgba(0x98989dff), Color::rgba(0x8e8e93ff)},
        // clang-format on
    };
    return entries;
}

Color highlightColor(ItemHighlight tag, bool dark) {
    for (const auto& entry : highlightColorEntries()) {
        if (entry.tag == tag) {
            return dark ? entry.dark : entry.light;
        }
    }
    return Color::rgba(0);
}

Color effectiveHighlightColor(SPItem const* item, const Color& fallback) {
    if (auto tag = item ? item->highlightColor() : std::nullopt) {
        return highlightColor(*tag, isDarkTheme());
    }
    return fallback;
}

QIcon highlightDotIcon(ItemHighlight tag, bool dark, bool current) {
    constexpr int size = 16;
    const qreal dpr = 2.0; // render at 2x; QIcon downscales on low-dpi
    QPixmap pixmap(size * dpr, size * dpr);
    pixmap.setDevicePixelRatio(dpr);
    pixmap.fill(Qt::transparent);
    QPainter p(&pixmap);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF r(0.5, 0.5, size - 1.0, size - 1.0);
    const QColor fill = toQColor(highlightColor(tag, dark));
    p.setBrush(fill);
    p.setPen(QPen(fill.darker(130), 1));
    p.drawEllipse(r.adjusted(0.5, 0.5, -0.5, -0.5));
    if (current) {
        QColor mark = fill.lightness() < 128 ? Qt::white : Qt::black;
        p.setPen(QPen(mark, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        QPainterPath check;
        check.moveTo(4.5, 8.5);
        check.lineTo(7, 11);
        check.lineTo(11.5, 5.5);
        p.drawPath(check);
    }
    return QIcon(pixmap);
}

HighlightColorRow::HighlightColorRow(QWidget* parent)
    : QWidget(parent) {
    auto row = new QHBoxLayout(this);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(1);

    for (const auto& entry : highlightColorEntries()) {
        auto btn = new QToolButton(this);
        btn->setAutoRaise(true);
        btn->setFixedSize(defaultButtonSize);
        btn->setIconSize(defaultIconSize);
        btn->setToolTip(_(entry.label));
        QObject::connect(btn, &QToolButton::clicked, this, [this, tag = entry.tag] { pick(tag); });
        _buttons.push_back(btn);
        row->addWidget(btn);
    }

    _clearButton = new QToolButton(this);
    _clearButton->setAutoRaise(true);
    _clearButton->setFixedSize(defaultButtonSize);
    _clearButton->setIconSize(defaultIconSize);
    _clearButton->setIcon(QIcon(":/icons/off-outline"));
    _clearButton->setToolTip(_("No highlight"));
    QObject::connect(_clearButton, &QToolButton::clicked, this, [this] { clear(); });
    row->addWidget(_clearButton);

    row->addStretch(1);

    refresh();
}

void HighlightColorRow::setTarget(SPItem* item, SPDocument* document) {
    _target = item;
    _document = document;
    refresh();
}

void HighlightColorRow::refresh() {
    const bool dark = isDarkTheme();
    const auto current = _target ? _target->_highlight : std::nullopt;
    for (size_t i = 0; i < _buttons.size(); ++i) {
        const auto& entry = highlightColorEntries()[i];
        _buttons[i]->setIcon(highlightDotIcon(entry.tag, dark, current == entry.tag));
    }
    _clearButton->setEnabled(current.has_value());
    setEnabled(_target != nullptr);
}

void HighlightColorRow::pick(ItemHighlight tag) {
    if (!_target || !_document) return;

    if (_target->_highlight == tag) {
        _target->clearHighlight();
        Inkscape::DocumentUndo::done(_document, RC_("Undo", "Clear highlight color"), "");
    } else {
        _target->setHighlight(tag);
        Inkscape::DocumentUndo::done(_document, RC_("Undo", "Set highlight color"), "");
    }
    refresh();
    if (_onPicked) _onPicked();
}

void HighlightColorRow::clear() {
    if (!_target || !_document || !_target->_highlight) return;

    _target->clearHighlight();
    Inkscape::DocumentUndo::done(_document, RC_("Undo", "Clear highlight color"), "");
    refresh();
    if (_onPicked) _onPicked();
}

QWidgetAction* makeHighlightColorAction(QMenu* menu, SPItem* target, SPDocument* document) {
    auto row = new HighlightColorRow(menu);
    row->setTarget(target, document);
    row->setOnPicked([menu] { menu->close(); });

    auto layout = row->layout();
    layout->setContentsMargins(10, 2, 10, 2);

    auto action = new QWidgetAction(menu);
    action->setDefaultWidget(row);
    return action;
}

} // namespace Linea::UI
