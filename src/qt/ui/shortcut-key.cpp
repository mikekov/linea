// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * ShortcutKey implementation.
 */

#include "shortcut-key.h"

#include <QAction>
#include <QApplication>
#include <QIcon>
#include <QKeyEvent>
#include <QLineEdit>
#include <QStyle>
#include <QTimer>

#include "ui_shortcut-key.h"
#include "widget-utils.h"

namespace Linea::UI {

namespace {

// Keys that can never be recorded as shortcuts — Escape cancels and
// Return/Enter accepts, in every modifier combination.
bool isReservedKey(int key) {
    return key == Qt::Key_Escape || key == Qt::Key_Return || key == Qt::Key_Enter;
}

bool isModifierKey(int key) {
    return key == Qt::Key_Shift || key == Qt::Key_Control || key == Qt::Key_Alt || key == Qt::Key_Meta ||
           key == Qt::Key_AltGr;
}

constexpr auto ModMask =
    Qt::ShiftModifier | Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier | Qt::KeypadModifier;

} // namespace

ShortcutKey::ShortcutKey(QWidget* parent)
    : QWidget(parent)
    , _ui(std::make_unique<Ui::ShortcutKey>()) {
    _ui->setupUi(this);
    // Required for the stylesheet to paint the row's outline ring.
    _ui->fieldRow->setAttribute(Qt::WA_StyledBackground, true);

    auto edit = _ui->keyField;
    // The field mirrors the recorded shortcut — text selection is meaningless.
    connect(edit, &QLineEdit::selectionChanged, edit, &QLineEdit::deselect);
    edit->installEventFilter(this);
    setFocusProxy(edit);

    _clear = edit->addAction(QIcon(":/icons/close-button"), QLineEdit::TrailingPosition);
    _clear->setToolTip(tr("Clear shortcut"));
    _clear->setVisible(false);
    connect(_clear, &QAction::triggered, this, [this] {
        clear();
        Q_EMIT captured();
    });
    UI::highlightEmbeddedIconsOnHover(edit);

    // The conflict row keeps its space when hidden, so the editor rows
    // don't jump when a warning appears or clears.
    auto retainSpace = [](QWidget* w) {
        auto sp = w->sizePolicy();
        sp.setRetainSizeWhenHidden(true);
        w->setSizePolicy(sp);
    };
    retainSpace(_ui->warningIcon);
    retainSpace(_ui->warningLabel);
    setWarning({});
}

ShortcutKey::~ShortcutKey() = default;

void ShortcutKey::setShortcut(const QKeySequence& seq) {
    _shortcut = seq;
    _ui->keyField->setText(seq.isEmpty() ? QString() : seq.toString(QKeySequence::NativeText));
    _clear->setVisible(!seq.isEmpty());
}

void ShortcutKey::clear() {
    setShortcut({});
}

void ShortcutKey::setWarning(const QString& tip) {
    const bool show = !tip.isEmpty();
    _ui->warningIcon->setVisible(show);
    _ui->warningLabel->setVisible(show);
    _ui->warningIcon->setToolTip(tip);
    _ui->warningLabel->setFullText(tip);
}

void ShortcutKey::setListening(bool on) {
    // The ring frames just the field row — the conflict row sits outside it.
    auto row = _ui->fieldRow;
    row->setProperty("class", on ? "shortcut-row-listening" : "shortcut-row");
    row->style()->unpolish(row);
    row->style()->polish(row);
    row->update();
}

bool ShortcutKey::eventFilter(QObject* watched, QEvent* event) {
    if (watched != _ui->keyField) {
        return QWidget::eventFilter(watched, event);
    }
    switch (event->type()) {
        case QEvent::FocusIn:
            Q_EMIT activated();
            return false; // let the field do its normal focus painting too
        case QEvent::FocusOut:
            // Focus can bounce in popups — report the loss only if it
            // actually landed on another widget once the event settles.
            QTimer::singleShot(0, this, [this] {
                const auto focused = QApplication::focusWidget();
                if (focused && focused != _ui->keyField) {
                    Q_EMIT deactivated();
                }
            });
            return false;
        case QEvent::MouseButtonPress:
            // Popups may never deliver FocusIn — a click means this field captures.
            Q_EMIT activated();
            // Move real keyboard focus too — otherwise it stays on the
            // previously focused field, and the next keypress lands there
            // and steals the capture ring back.
            _ui->keyField->setFocus(Qt::MouseFocusReason);
            return QWidget::eventFilter(watched, event);
        case QEvent::KeyPress:
            // A keypress reaching the filter means this field is the capture
            // target even when no FocusIn was delivered.
            Q_EMIT activated();
            return handleKeyPress(static_cast<QKeyEvent*>(event));
        default:
            return QWidget::eventFilter(watched, event);
    }
}

bool ShortcutKey::handleKeyPress(QKeyEvent* ke) {
    const int key = ke->key();
    const auto mods = ke->modifiers() & ModMask;

    if (isReservedKey(key)) {
        if (mods == Qt::NoModifier) {
            if (key == Qt::Key_Escape) {
                Q_EMIT canceled();
            } else {
                Q_EMIT accepted();
            }
        }
        // Swallowed either way: Esc/Enter are never shortcuts.
        return true;
    }
    if (isModifierKey(key)) {
        return true; // wait for a non-modifier key
    }

    setShortcut(QKeySequence(mods | key));
    Q_EMIT captured();
    return true;
}

} // namespace Linea::UI
