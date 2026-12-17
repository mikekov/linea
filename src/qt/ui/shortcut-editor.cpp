// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * A widget for editing the keyboard shortcuts of a single action.
 */

#include "shortcut-editor.h"

#include <QAction>
#include <QApplication>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLineEdit>
#include <QPushButton>
#include <QStyle>
#include <QTimer>
#include <QToolButton>

#include "actions/action-registry.h"
#include "ui/shortcut-manager.h"
#include "ui_shortcut-editor.h"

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

ShortcutEditor::ShortcutEditor(QWidget* parent)
    : QWidget(parent)
    , _ui(std::make_unique<Ui::ShortcutEditor>()) {
    _ui->setupUi(this);
    connect(_ui->plusButton, &QToolButton::clicked, this, [this] { _addRow({}); });
    connect(_ui->resetButton, &QPushButton::clicked, this, &ShortcutEditor::resetRequested);
    connect(_ui->okButton, &QPushButton::clicked, this, &ShortcutEditor::accepted);
    connect(_ui->cancelButton, &QPushButton::clicked, this, &ShortcutEditor::canceled);
}

ShortcutEditor::~ShortcutEditor() = default;

void ShortcutEditor::setActionId(const QString& id) {
    _actionId = id;
}

void ShortcutEditor::setActionLabel(const QString& text) {
    _ui->actionLabel->setFullText(text);
}

void ShortcutEditor::setShortcuts(const QList<QKeySequence>& seqs) {
    while (_rows.size() > 1) {
        _removeRow(_rows.last().widget);
    }
    // Row 1 is permanent — clear it rather than remove it.
    if (!_rows.isEmpty()) {
        _rows.first().edit->clear();
        _rows.first().edit->setProperty("shortcut", {});
    }
    for (int i = 0; i < seqs.size() && i < MaxRows; ++i) {
        if (i == 0 && !_rows.isEmpty()) {
            _rows.first().edit->setText(seqs[i].toString(QKeySequence::NativeText));
            _rows.first().edit->setProperty("shortcut", seqs[i]);
        } else {
            _addRow(seqs[i]);
        }
    }
    if (_rows.isEmpty()) {
        _addRow({});
    }
    _rows.first().edit->setFocus();
    // Popups may forward keys to the stored focus target without FocusIn.
    _setListeningEdit(_rows.first().edit);
    _updateResetEnabled();
    _updateAllConflicts();
}

void ShortcutEditor::setDefaultShortcuts(const QList<QKeySequence>& seqs) {
    _defaults = seqs;
    _updateResetEnabled();
}

QList<QKeySequence> ShortcutEditor::shortcuts() const {
    QList<QKeySequence> out;
    for (const auto& row : _rows) {
        const auto seq = row.edit->property("shortcut").value<QKeySequence>();
        if (!seq.isEmpty()) {
            out << seq;
        }
    }
    return out;
}

void ShortcutEditor::_addRow(const QKeySequence& seq) {
    if (_rows.size() >= MaxRows) return;

    auto row = new QWidget(this);
    // Required for the stylesheet to paint the row's outline ring.
    row->setAttribute(Qt::WA_StyledBackground, true);
    row->setProperty("class", "shortcut-row");
    auto layout = new QHBoxLayout(row);
    // Reserve the ring's 2px — the field would paint over the border otherwise.
    layout->setContentsMargins(2, 2, 2, 2);

    auto edit = new QLineEdit(row);
    edit->setReadOnly(true);
    edit->setPlaceholderText(tr("Press shortcut…"));
    edit->installEventFilter(this);
    // The field mirrors the recorded shortcut — text selection is meaningless.
    connect(edit, &QLineEdit::selectionChanged, edit, &QLineEdit::deselect);
    if (!seq.isEmpty()) {
        edit->setText(seq.toString(QKeySequence::NativeText));
        edit->setProperty("shortcut", seq);
    }
    auto warning = edit->addAction(QIcon(":/icons/warning"), QLineEdit::TrailingPosition);
    warning->setVisible(false);
    layout->addWidget(edit);

    const int gridRow = _rows.size() + 2; // row 0 = label, row 1 = spacer
    _ui->mainLayout->addWidget(row, gridRow, 1);

    // Rows 2+ get a minus button in column 0; row 1 has no icons.
    QToolButton* minus = nullptr;
    if (!_rows.isEmpty()) {
        minus = new QToolButton(this);
        minus->setIcon(QIcon(":/icons/minus"));
        minus->setToolTip(tr("Remove this shortcut"));
        minus->setAutoRaise(true);
        _ui->mainLayout->addWidget(minus, gridRow, 0);
        connect(minus, &QToolButton::clicked, this, [this, row] { _removeRow(row); });
    }

    _rows.append({row, edit, minus, warning});
    edit->setFocus();
    _setListeningEdit(edit);
    _relayout();
}

void ShortcutEditor::_removeRow(QWidget* row) {
    // Row 1 cannot be removed.
    for (int i = 1; i < _rows.size(); ++i) {
        if (_rows[i].widget == row) {
            if (_rows[i].edit == _listening) {
                _listening = nullptr;
            }
            _ui->mainLayout->removeWidget(row);
            if (_rows[i].minus) {
                _ui->mainLayout->removeWidget(_rows[i].minus);
                _rows[i].minus->deleteLater();
            }
            _rows.removeAt(i);
            row->deleteLater();
            break;
        }
    }
    _relayout();
    _updateResetEnabled();
    _updateAllConflicts(); // removing a row may clear a duplicate binding
}

void ShortcutEditor::_updateResetEnabled() {
    _ui->resetButton->setEnabled(shortcuts() != _defaults);
}

// Flags sequences that collide with another action's binding or are
// duplicated across rows of this editor; a warning icon inside the field
// names the clash on hover.
void ShortcutEditor::_updateConflict(QLineEdit* edit) {
    QAction* warning = nullptr;
    for (const auto& row : _rows) {
        if (row.edit == edit) {
            warning = row.warning;
            break;
        }
    }
    if (!warning) return;

    const auto seq = edit->property("shortcut").value<QKeySequence>();
    QStringList clashes;
    if (!seq.isEmpty()) {
        auto& manager = ShortcutManager::instance();
        auto& registry = ActionRegistry::get();
        for (const auto& id : registry.actionIds()) {
            const auto qid = QString::fromStdString(id);
            if (qid == _actionId || !manager.shortcuts(qid).contains(seq)) {
                continue;
            }
            auto action = registry.action(id);
            const auto fullLabel = action->property("full_label").toString();
            clashes << (!fullLabel.isEmpty() ? fullLabel : (!action->text().isEmpty() ? action->text() : qid));
        }
        for (const auto& row : _rows) {
            if (row.edit != edit && row.edit->property("shortcut").value<QKeySequence>() == seq) {
                clashes << tr("this action");
                break;
            }
        }
    }
    warning->setVisible(!clashes.isEmpty());
    warning->setToolTip(clashes.isEmpty() ? QString() : tr("Also bound to: %1").arg(clashes.join(", ")));
}

void ShortcutEditor::_updateAllConflicts() {
    for (const auto& row : _rows) {
        _updateConflict(row.edit);
    }
}

void ShortcutEditor::_setListeningEdit(QLineEdit* target) {
    if (_listening == target) {
        return;
    }
    if (_listening) {
        auto row = _listening->parentWidget();
        row->setProperty("class", "shortcut-row");
        row->style()->unpolish(row);
        row->style()->polish(row);
        row->update();
    }
    _listening = target;
    if (target) {
        auto row = target->parentWidget();
        row->setProperty("class", "shortcut-row-listening");
        row->style()->unpolish(row);
        row->style()->polish(row);
        row->update();
    }
}

// Keep rows consecutive below the label and the plus button under the last one.
void ShortcutEditor::_relayout() {
    for (int i = 0; i < _rows.size(); ++i) {
        _ui->mainLayout->addWidget(_rows[i].widget, i + 2, 1);
        if (_rows[i].minus) {
            _ui->mainLayout->addWidget(_rows[i].minus, i + 2, 0);
        }
    }
    _ui->mainLayout->addWidget(_ui->plusButton, _rows.size() + 2, 0);
    _ui->plusButton->setVisible(_rows.size() < MaxRows);
}

void ShortcutEditor::showEvent(QShowEvent* event) {
    QWidget::showEvent(event);
    // Popup windows keep focus on themselves — keys land on the popup, not a
    // field. Intercept there so Tab/keys always reach the ringed field.
    auto w = window();
    if (w != this && (w->windowFlags() & Qt::Popup) == Qt::Popup) {
        w->installEventFilter(this);
    }
}

bool ShortcutEditor::eventFilter(QObject* watched, QEvent* event) {
    if (watched == window()) {
        // Keys arriving at the popup go to the capture field.
        if (event->type() == QEvent::KeyPress && _listening) {
            return _handleKeyPress(static_cast<QKeyEvent*>(event), _listening);
        }
        return QWidget::eventFilter(watched, event);
    }
    auto edit = qobject_cast<QLineEdit*>(watched);
    if (!edit) {
        return QWidget::eventFilter(watched, event);
    }
    switch (event->type()) {
        case QEvent::FocusIn:
            _setListeningEdit(edit);
            return false; // let the field do its normal focus painting too
        case QEvent::FocusOut:
            if (edit == _listening) {
                // Focus can bounce in popups — unmark only if it actually
                // landed on another widget once the event settles.
                QTimer::singleShot(0, this, [this, edit] {
                    const auto focused = QApplication::focusWidget();
                    if (_listening == edit && focused && focused != edit) {
                        _setListeningEdit(nullptr);
                    }
                });
            }
            return false;
        case QEvent::MouseButtonPress:
            // Popups may never deliver FocusIn — a click means this field captures.
            _setListeningEdit(edit);
            return QWidget::eventFilter(watched, event);
        case QEvent::KeyPress:
            // A keypress reaching the filter means this field is the capture
            // target even when no FocusIn was delivered.
            _setListeningEdit(edit);
            return _handleKeyPress(static_cast<QKeyEvent*>(event), edit);
        default:
            return QWidget::eventFilter(watched, event);
    }
}

bool ShortcutEditor::_handleKeyPress(QKeyEvent* ke, QLineEdit* edit) {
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

    const auto seq = QKeySequence(mods | key);
    edit->setText(seq.toString(QKeySequence::NativeText));
    edit->setProperty("shortcut", seq);
    _updateResetEnabled();
    _updateAllConflicts(); // other rows may hold the same chord
    return true;
}

} // namespace Linea::UI
