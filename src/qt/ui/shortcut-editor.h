// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * A widget for editing the keyboard shortcuts of a single action.
 */

#ifndef LINEA_UI_SHORTCUT_EDITOR_H
#define LINEA_UI_SHORTCUT_EDITOR_H

#include <QKeySequence>
#include <QList>
#include <QWidget>
#include <memory>

class QShowEvent;
class QToolButton;

namespace Ui {
class ShortcutEditor;
}

namespace Linea::UI {

class ShortcutKey;

/**
 * Edits the shortcut list of one action.
 *
 * Row 1 shows the primary shortcut and has no icons; rows 2-4 are added via
 * the plus button and each carry a minus button for removal. Each row's
 * ShortcutKey field does the chord capture and reserved-key handling.
 */
class ShortcutEditor : public QWidget {
    Q_OBJECT

public:
    explicit ShortcutEditor(QWidget* parent = nullptr);
    ~ShortcutEditor() override;

    void setActionId(const QString& id);
    void setActionLabel(const QString& text);
    void setShortcuts(const QList<QKeySequence>& seqs);
    void setDefaultShortcuts(const QList<QKeySequence>& seqs);
    QList<QKeySequence> shortcuts() const;

Q_SIGNALS:
    void accepted();
    void canceled();
    // The host is expected to remove the user override and persist.
    void resetRequested();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void showEvent(QShowEvent* event) override;

private:
    static constexpr int MaxRows = 4;

    void _addRow(const QKeySequence& seq);
    void _removeRow(ShortcutKey* key);
    void _relayout();
    void _setListening(ShortcutKey* target);
    void _updateConflict(ShortcutKey* key);
    void _updateAllConflicts();
    void _updateResetEnabled();

    std::unique_ptr<Ui::ShortcutEditor> _ui;

    struct Row {
        ShortcutKey* key;   // capture row in grid col 1
        QToolButton* minus; // in grid col 0, nullptr for row 1
    };
    QList<Row> _rows;
    QList<QKeySequence> _defaults;
    QString _actionId;
    ShortcutKey* _listening = nullptr;
};

} // namespace Linea::UI

#endif
