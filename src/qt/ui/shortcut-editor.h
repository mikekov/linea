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

class QAction;
class QKeyEvent;
class QLineEdit;
class QShowEvent;
class QToolButton;

namespace Ui {
class ShortcutEditor;
}

namespace Linea::UI {

/**
 * Edits the shortcut list of one action.
 *
 * Row 1 shows the primary shortcut and has no icons; rows 2-4 are added via
 * the plus button and each carry a minus button for removal. Escape and
 * Return/Enter emit canceled()/accepted() and are never recorded as
 * shortcuts, with or without modifiers.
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
    void _removeRow(QWidget* row);
    void _relayout();
    void _setListeningEdit(QLineEdit* target);
    void _updateConflict(QLineEdit* edit);
    void _updateAllConflicts();
    void _updateResetEnabled();
    bool _handleKeyPress(QKeyEvent* ke, QLineEdit* edit);

    std::unique_ptr<Ui::ShortcutEditor> _ui;

    struct Row {
        QWidget* widget;    // ring wrapper in grid col 1
        QLineEdit* edit;
        QToolButton* minus; // in grid col 0, nullptr for row 1
        QAction* warning;   // conflict icon inside the field's trailing edge
    };
    QList<Row> _rows;
    QList<QKeySequence> _defaults;
    QString _actionId;
    QLineEdit* _listening = nullptr;
};

} // namespace Linea::UI

#endif
