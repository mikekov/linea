// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * A widget for editing the keyboard shortcuts of a single action.
 */

#include "shortcut-editor.h"

#include <QAction>
#include <QKeyEvent>
#include <QPushButton>
#include <QToolButton>

#include "actions/action-registry.h"
#include "shortcut-key.h"
#include "ui/shortcut-manager.h"
#include "ui_shortcut-editor.h"

namespace Linea::UI {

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
        _removeRow(_rows.last().key);
    }
    // Row 1 is permanent — clear it rather than remove it.
    if (!_rows.isEmpty()) {
        _rows.first().key->clear();
    }
    for (int i = 0; i < seqs.size() && i < MaxRows; ++i) {
        if (i == 0 && !_rows.isEmpty()) {
            _rows.first().key->setShortcut(seqs[i]);
        } else {
            _addRow(seqs[i]);
        }
    }
    if (_rows.isEmpty()) {
        _addRow({});
    }
    _rows.first().key->setFocus();
    // Popups may forward keys to the stored focus target without FocusIn.
    _setListening(_rows.first().key);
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
        const auto seq = row.key->shortcut();
        if (!seq.isEmpty()) {
            out << seq;
        }
    }
    return out;
}

void ShortcutEditor::_addRow(const QKeySequence& seq) {
    if (_rows.size() >= MaxRows) return;

    auto key = new ShortcutKey(this);
    key->setShortcut(seq);
    connect(key, &ShortcutKey::activated, this, [this, key] { _setListening(key); });
    connect(key, &ShortcutKey::deactivated, this, [this, key] {
        if (_listening == key) {
            _setListening(nullptr);
        }
    });
    connect(key, &ShortcutKey::captured, this, [this] {
        _updateResetEnabled();
        _updateAllConflicts(); // other rows may hold the same chord
    });
    connect(key, &ShortcutKey::accepted, this, &ShortcutEditor::accepted);
    connect(key, &ShortcutKey::canceled, this, &ShortcutEditor::canceled);

    const int gridRow = _rows.size() + 2; // row 0 = label, row 1 = spacer
    _ui->mainLayout->addWidget(key, gridRow, 1);

    // Rows 2+ get a minus button in column 0; row 1 has no icons.
    QToolButton* minus = nullptr;
    if (!_rows.isEmpty()) {
        minus = new QToolButton(this);
        minus->setIcon(QIcon(":/icons/minus"));
        minus->setToolTip(tr("Remove this shortcut"));
        minus->setAutoRaise(true);
        _ui->mainLayout->addWidget(minus, gridRow, 0);
        connect(minus, &QToolButton::clicked, this, [this, key] { _removeRow(key); });
    }

    _rows.append({key, minus});
    key->setFocus();
    _setListening(key);
    _relayout();
}

void ShortcutEditor::_removeRow(ShortcutKey* key) {
    // Row 1 cannot be removed.
    for (int i = 1; i < _rows.size(); ++i) {
        if (_rows[i].key == key) {
            if (key == _listening) {
                _listening = nullptr;
            }
            _ui->mainLayout->removeWidget(key);
            if (_rows[i].minus) {
                _ui->mainLayout->removeWidget(_rows[i].minus);
                _rows[i].minus->deleteLater();
            }
            _rows.removeAt(i);
            key->deleteLater();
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
void ShortcutEditor::_updateConflict(ShortcutKey* key) {
    const auto seq = key->shortcut();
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
            if (row.key != key && row.key->shortcut() == seq) {
                clashes << tr("this action");
                break;
            }
        }
    }
    key->setWarning(clashes.isEmpty() ? QString() : tr("Used by: %1").arg(clashes.join(", ")));
}

void ShortcutEditor::_updateAllConflicts() {
    for (const auto& row : _rows) {
        _updateConflict(row.key);
    }
}

void ShortcutEditor::_setListening(ShortcutKey* target) {
    if (_listening == target) {
        return;
    }
    if (_listening) {
        _listening->setListening(false);
    }
    _listening = target;
    if (target) {
        target->setListening(true);
    }
}

// Keep rows consecutive below the label and the plus button under the last one.
void ShortcutEditor::_relayout() {
    for (int i = 0; i < _rows.size(); ++i) {
        _ui->mainLayout->addWidget(_rows[i].key, i + 2, 1);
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
            return _listening->handleKeyPress(static_cast<QKeyEvent*>(event));
        }
    }
    return QWidget::eventFilter(watched, event);
}

} // namespace Linea::UI
