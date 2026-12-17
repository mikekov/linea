// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * A widget for browsing and filtering actions and their keyboard shortcuts.
 */

#ifndef LINEA_UI_SHORTCUT_BROWSER_H
#define LINEA_UI_SHORTCUT_BROWSER_H

#include <QHash>
#include <QPointer>
#include <QWidget>
#include <memory>
#include <sigc++/connection.h>

class QModelIndex;
class QSortFilterProxyModel;
class QStandardItem;
class QStandardItemModel;
class QString;

namespace Ui {
class ShortcutBrowser;
}

namespace Linea::UI {

/**
 * A searchable tree of all registered actions, grouped by section.
 *
 * Columns: Action label | Shortcut(s). The filter box matches against the
 * label, the shortcut text, the tooltip, and the action id. Actions whose
 * shortcuts were customized by the user are shown in bold.
 *
 * Editing of shortcuts is intentionally not handled here; this widget only
 * displays the current bindings reported by ShortcutManager.
 */
class ShortcutBrowser : public QWidget {
    Q_OBJECT

public:
    explicit ShortcutBrowser(QWidget* parent = nullptr);
    ~ShortcutBrowser() override;

private:
    void _populate();
    void _updateShortcuts(const QString& actionId);
    void _editShortcuts(const QModelIndex& index);

    std::unique_ptr<Ui::ShortcutBrowser> _ui;
    QStandardItemModel* _model;
    QSortFilterProxyModel* _proxy;
    QHash<QString, QStandardItem*> _actionItems; // action id -> shortcut cell
    QPointer<class PopupMenu> _activeEditor;
    sigc::connection _shortcutsConn;
};

} // namespace Linea::UI

#endif
