// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * A widget for browsing and filtering actions and their keyboard shortcuts.
 */

#include "shortcut-browser.h"

#include <algorithm>

#include <QFileDialog>
#include <QHeaderView>
#include <QKeySequence>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QStyledItemDelegate>
#include <QMap>
#include <QRegularExpression>
#include <QSet>
#include <QSortFilterProxyModel>
#include <QStandardItemModel>
#include <QToolButton>
#include <QTreeView>

#include "actions/action-registry.h"
#include "popup-menu.h"
#include "shortcut-editor.h"
#include "widget-utils.h"
#include "ui/shortcut-manager.h"
#include "ui_shortcut-browser.h"

namespace Linea::UI {

namespace {

constexpr int ColAction = 0;
constexpr int ColShortcut = 1;
constexpr int RoleActionId = Qt::UserRole + 1;
constexpr int RoleSearchTokens = Qt::UserRole + 2;
constexpr int RoleSequences = Qt::UserRole + 3;

// Modifier glyphs per platform — one chip per modifier, Apple order ⌃⌥⇧⌘.
QList<QPair<QString, bool>> shortcutChips(const QKeySequence& seq) {
    QList<QPair<QString, bool>> chips; // (text, isModifier)
    for (int i = 0; i < seq.count(); ++i) {
        const int combined = seq[i].toCombined();
        const auto mods = combined & (Qt::ShiftModifier | Qt::ControlModifier | Qt::AltModifier |
                                      Qt::MetaModifier | Qt::KeypadModifier);
        const int key = combined & ~static_cast<int>(mods);
        auto add = [&chips](const QString& text, bool mod) {
            if (!text.isEmpty()) chips.append({text, mod});
        };
#ifdef Q_OS_MACOS
        if (mods & Qt::MetaModifier) add("⌃", true);
        if (mods & Qt::AltModifier) add("⌥", true);
        if (mods & Qt::ShiftModifier) add("⇧", true);
        if (mods & Qt::ControlModifier) add("⌘", true);
        if (mods & Qt::KeypadModifier) add("num", true);
#else
        if (mods & Qt::ControlModifier) add("Ctrl", true);
        if (mods & Qt::MetaModifier) add("Meta", true);
        if (mods & Qt::AltModifier) add("Alt", true);
        if (mods & Qt::ShiftModifier) add("Shift", true);
        if (mods & Qt::KeypadModifier) add("Num", true);
#endif
        add(QKeySequence(key).toString(QKeySequence::NativeText), false);
    }
    return chips;
}

// Renders each shortcut as keycap chips — rounded rect per key part.
class ShortcutDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    void paint(QPainter* painter, const QStyleOptionViewItem& option,
               const QModelIndex& index) const override {
        QStyleOptionViewItem opt = option;
        initStyleOption(&opt, index);
        opt.text.clear(); // chips replace the display text
        opt.widget->style()->drawControl(QStyle::CE_ItemViewItem, &opt, painter, opt.widget);
        const auto seqs = index.data(RoleSequences).value<QList<QKeySequence>>();
        if (seqs.isEmpty()) return;

        painter->save();
        painter->setClipRect(opt.rect);
        painter->setRenderHint(QPainter::Antialiasing);
        const auto& pal = opt.palette;
        const bool selected = opt.state & QStyle::State_Selected;
        const auto fill = pal.color(QPalette::Midlight);//selected ? QPalette::Dark : QPalette::Midlight);
        const auto edge = colorWithAlpha(pal.color(QPalette::Text), 0.15f);
        const auto textColor = pal.color(selected ? QPalette::HighlightedText : QPalette::ButtonText);
        painter->setFont(chipFont(opt.font));

        int x = opt.rect.left() + 4;
        const int cy = opt.rect.center().y();
        const QFontMetrics fm(painter->font());
        for (const auto& seq : seqs) {
            for (const auto& chip : shortcutChips(seq)) {
                const int w = fm.horizontalAdvance(chip.first) + ChipPadH * 2;
                const QRect r(x, cy - ChipH / 2, w, ChipH);
                painter->setPen(QPen(edge, 1));
                painter->setBrush(fill);
                painter->drawRoundedRect(r, ChipRadius, ChipRadius);
                painter->setPen(textColor);
                painter->drawText(r, Qt::AlignCenter, chip.first);
                x += w + ChipGap;
            }
            x += SeqGap;
        }
        painter->restore();
    }

    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override {
        auto size = QStyledItemDelegate::sizeHint(option, index);
        const auto seqs = index.data(RoleSequences).value<QList<QKeySequence>>();
        const QFontMetrics fm(chipFont(option.font));
        int w = 4;
        for (const auto& seq : seqs) {
            for (const auto& chip : shortcutChips(seq)) {
                w += fm.horizontalAdvance(chip.first) + ChipPadH * 2 + ChipGap;
            }
            w += SeqGap;
        }
        // Cap the column contribution — a long multi-binding row must not starve
        // the Action column; overflow chips are clipped in paint().
        size.setWidth(qMin(qMax(size.width(), w), MaxColumnWidth));
        size.setHeight(qMax(size.height(), ChipH + 6));
        return size;
    }

private:
    static QFont chipFont(const QFont& base) {
        auto f = base;
        if (f.pointSizeF() > 0) {
            f.setPointSizeF(f.pointSizeF() * 0.85);
        } else {
            f.setPixelSize(qRound(f.pixelSize() * 0.85));
        }
        return f;
    }

    static constexpr int ChipPadH = 3;
    static constexpr int ChipGap = 3;
    static constexpr int SeqGap = 8;
    static constexpr int ChipH = 18;
    static constexpr int ChipRadius = 3;
    static constexpr int MaxColumnWidth = 200;
};

QString shortcutsText(const QString& actionId) {
    QStringList parts;
    for (const auto& seq : ShortcutManager::instance().shortcuts(actionId)) {
        parts << seq.toString(QKeySequence::NativeText);
    }
    return parts.join(", ");
}

// Alias names a user might type for each modifier. In QKeySequence portable
// terms, Qt::ControlModifier is the Command key on macOS and Qt::MetaModifier
// is the physical Control key — "ctrl"/"control" mean the physical ⌃ key.
QStringList modifierAliases(Qt::KeyboardModifier mod) {
    switch (mod) {
        case Qt::ControlModifier:
#ifdef Q_OS_MACOS
            return {"cmd", "command"}; // ⌘ Command
#else
            return {"ctrl", "control", "cmd"};
#endif
        case Qt::MetaModifier:
#ifdef Q_OS_MACOS
            return {"ctrl", "control"}; // ⌃ Control
#else
            return {"meta", "win", "super"};
#endif
        case Qt::AltModifier:
            return {"alt", "option", "opt"}; // ⌥ Option
        case Qt::ShiftModifier:
            return {"shift"};
        default:
            return {};
    }
}

// Extra names for keys whose portable name differs from what users type.
const QHash<QString, QStringList> keyAliases = {
    {"esc", {"escape"}},     {"del", {"delete"}},     {"ins", {"insert"}},
    {"pgup", {"pageup"}},    {"pgdn", {"pagedown"}},  {"backspace", {"bs"}},
    {"return", {"enter"}},   {"enter", {"return"}},
};

// Space-separated lowercase token set covering every alias of every bound
// modifier and key, for order-insensitive filtering ("cmd+p", "shift tab").
QString shortcutsSearchTokens(const QString& actionId) {
    QSet<QString> tokens;
    for (const auto& seq : ShortcutManager::instance().shortcuts(actionId)) {
        for (uint i = 0; i < seq.count(); ++i) {
            const auto combo = seq[i];
            for (auto mod : {Qt::ControlModifier, Qt::AltModifier, Qt::ShiftModifier, Qt::MetaModifier}) {
                if (combo.keyboardModifiers() & mod) {
                    for (const auto& alias : modifierAliases(mod)) {
                        tokens.insert(alias);
                    }
                }
            }
            const auto key = QKeySequence(QKeyCombination(combo.key())).toString(QKeySequence::PortableText).toLower();
            tokens.insert(key);
            for (const auto& alias : keyAliases.value(key)) {
                tokens.insert(alias);
            }
        }
    }
    return QStringList(tokens.begin(), tokens.end()).join(' ');
}

// Accepts rows whose label, shortcut text, tooltip, or action id contain the
// filter, and keeps all children of a group whose title matches. Non-matching
// parents of matching children stay visible via recursive filtering.
class ShortcutFilterModel : public QSortFilterProxyModel {
public:
    using QSortFilterProxyModel::QSortFilterProxyModel;

    void setFilterText(const QString& text) {
        if (_filter == text) return;
        beginFilterChange();
        _filter = text;
        endFilterChange();
    }

protected:
    bool filterAcceptsRow(int row, const QModelIndex& parent) const override {
        if (_filter.isEmpty()) return true;

        // A single uppercase letter or digit is a key query — "which actions
        // bind this key?" — matched against bound sequences only, or every
        // label containing that character would flood the result. Qt key
        // codes for letters/digits equal their character codes (Key_S == 'S').
        const auto source = sourceModel();
        const auto keys = source->index(row, ColShortcut, parent);
        if (_filter.size() == 1) {
            const auto ch = _filter[0];
            if (ch.isUpper() || ch.isDigit()) {
                const auto seqs = keys.data(RoleSequences).value<QList<QKeySequence>>();
                return std::any_of(seqs.begin(), seqs.end(), [ch](const QKeySequence& seq) {
                    for (uint i = 0; i < seq.count(); ++i) {
                        if (QKeyCombination(seq[i]).key() == ch.unicode()) return true;
                    }
                    return false;
                });
            }
        }

        auto match = [this](const QModelIndex& index) {
            return index.data().toString().contains(_filter, Qt::CaseInsensitive) ||
                   index.data(RoleActionId).toString().contains(_filter, Qt::CaseInsensitive) ||
                   index.data(Qt::ToolTipRole).toString().contains(_filter, Qt::CaseInsensitive);
        };
        const auto label = source->index(row, ColAction, parent);
        if (match(label) || match(keys)) {
            return true;
        }
        // Modifier/key token match: "cmd", "option+p", "shift tab" — every
        // typed token must be one of the row's shortcut tokens (any order).
        const auto rowTokens =
            keys.data(RoleSearchTokens).toString().split(' ', Qt::SkipEmptyParts);
        const auto wanted = _filter.split(QRegularExpression("[\\s+]+"), Qt::SkipEmptyParts);
        if (!wanted.isEmpty() && !rowTokens.isEmpty() &&
            std::all_of(wanted.begin(), wanted.end(), [&rowTokens](const QString& w) {
                return rowTokens.contains(w.toLower());
            })) {
            return true;
        }
        // Child of a top-level group whose own title matched.
        return parent.isValid() && !parent.parent().isValid() &&
               parent.data().toString().contains(_filter, Qt::CaseInsensitive);
    }

private:
    QString _filter;
};

} // namespace

ShortcutBrowser::ShortcutBrowser(QWidget* parent)
    : QWidget(parent)
    , _ui(std::make_unique<Ui::ShortcutBrowser>())
    , _model(new QStandardItemModel(this))
    , _proxy(new ShortcutFilterModel(this)) {
    _ui->setupUi(this);

    _proxy->setSourceModel(_model);
    _proxy->setRecursiveFilteringEnabled(true);
    _ui->treeView->setModel(_proxy);

    auto menu = new QMenu(this);
    auto exportAction = menu->addAction(tr("Export Custom Shortcuts…"));
    connect(exportAction, &QAction::triggered, this, [this] {
        const auto path = QFileDialog::getSaveFileName(
            this, tr("Export Shortcuts"), QStringLiteral("linea-shortcuts.xml"),
            tr("Shortcut files (*.xml)"));
        if (path.isEmpty()) return;
        if (!ShortcutManager::instance().exportUserShortcuts(path)) {
            QMessageBox::warning(this, tr("Export Shortcuts"),
                                 tr("Could not write shortcuts to %1.").arg(path));
        }
    });
    auto importAction = menu->addAction(tr("Import Shortcuts…"));
    connect(importAction, &QAction::triggered, this, [this] {
        const auto path = QFileDialog::getOpenFileName(
            this, tr("Import Shortcuts"), QString(), tr("Shortcut files (*.xml)"));
        if (path.isEmpty()) return;
        // Replaces all current customizations with the file's bindings.
        if (!ShortcutManager::instance().importShortcuts(path)) {
            QMessageBox::warning(this, tr("Import Shortcuts"),
                                 tr("Could not read shortcuts from %1.").arg(path));
        }
    });
    _ui->menuButton->setMenu(menu);

    connect(_ui->filterEdit, &QLineEdit::textChanged, this, [this](const QString& text) {
        static_cast<ShortcutFilterModel*>(_proxy)->setFilterText(text);
        if (!text.isEmpty()) {
            _ui->treeView->expandAll();
        }
    });

    connect(_ui->treeView, &QTreeView::clicked, this,
            [this](const QModelIndex& index) { _editShortcuts(index); });
    connect(_ui->treeView, &QTreeView::doubleClicked, this, [this](const QModelIndex& index) {
        if (index.column() == ColAction) {
            _editShortcuts(index.siblingAtColumn(ColShortcut));
        }
    });

    _populate();
    _ui->treeView->expandAll();

    // Column resize modes must be set after the model has columns.
    auto header = _ui->treeView->header();
    header->setStretchLastSection(false);
    header->setSectionResizeMode(ColAction, QHeaderView::Stretch);
    header->setSectionResizeMode(ColShortcut, QHeaderView::ResizeToContents);
    _ui->treeView->setItemDelegateForColumn(ColShortcut, new ShortcutDelegate(_ui->treeView));

    _shortcutsConn = ShortcutManager::instance().shortcutChanged.connect(
        [this](const QString& actionId, const QKeySequence&) { _updateShortcuts(actionId); });
}

ShortcutBrowser::~ShortcutBrowser() {
    _shortcutsConn.disconnect();
}

void ShortcutBrowser::_populate() {
    _model->clear();
    _model->setHorizontalHeaderLabels({tr("Action"), tr("Shortcut")});
    _actionItems.clear();

    QMap<QString, QStandardItem*> groups;
    auto& registry = ActionRegistry::get();
    for (const auto& id : registry.actionIds()) {
        auto action = registry.action(id);
        const auto qid = QString::fromStdString(id);
        const QString section = action->property("section").toString();
        const auto groupKey = section.isEmpty() ? tr("Other") : section;
        auto& group = groups[groupKey];
        if (!group) {
            group = new QStandardItem(groupKey);
            group->setEditable(false);
        }
        const auto fullLabel = action->property("full_label").toString();
        const auto text = !fullLabel.isEmpty() ? fullLabel : action->text();
        auto label = new QStandardItem(text.isEmpty() ? qid : text);
        label->setEditable(false);
        label->setData(qid, RoleActionId);
        label->setToolTip(action->toolTip());
        auto keys = new QStandardItem();
        keys->setEditable(false);
        keys->setData(qid, RoleActionId);
        group->appendRow({label, keys});
        _actionItems.insert(qid, keys);
    }

    const auto sortedGroups = groups.values();
    for (auto group : sortedGroups) {
        group->sortChildren(ColAction);
        _model->appendRow({group, new QStandardItem()});
    }
    _updateShortcuts(QString());
}

void ShortcutBrowser::_updateShortcuts(const QString& actionId) {
    auto& manager = ShortcutManager::instance();
    if (actionId.isEmpty()) {
        // Mass reset: refresh every row.
        for (auto it = _actionItems.begin(); it != _actionItems.end(); ++it) {
            _updateShortcuts(it.key());
        }
        return;
    }
    auto item = _actionItems.value(actionId);
    if (!item) return;
    item->setText(shortcutsText(actionId));
    item->setData(QVariant::fromValue(manager.shortcuts(actionId)), RoleSequences);
    item->setData(shortcutsSearchTokens(actionId), RoleSearchTokens);
    const bool userSet = manager.isUserSet(actionId);
    auto font = item->font();
    font.setBold(userSet);
    item->setFont(font);
    // Bold the label too so customization is visible while scanning the tree.
    if (auto parent = item->parent()) {
        if (auto label = parent->child(item->row(), ColAction)) {
            font = label->font();
            font.setBold(userSet);
            label->setFont(font);
        }
    }
}

void ShortcutBrowser::_editShortcuts(const QModelIndex& index) {
    if (index.column() != ColShortcut || _activeEditor) {
        return; // only the shortcut cell opens the editor
    }
    const auto source = _proxy->mapToSource(index);
    const auto id = source.siblingAtColumn(ColAction).data(RoleActionId).toString();
    if (id.isEmpty()) {
        return; // group row — nothing to edit
    }
    const auto label = source.siblingAtColumn(ColAction).data().toString();

    auto popup = new PopupMenu(_ui->treeView);
    popup->setAttribute(Qt::WA_DeleteOnClose);
    _activeEditor = popup;
    auto editor = new ShortcutEditor(popup);
    editor->setActionId(id);
    editor->setActionLabel(label);
    editor->setFixedWidth(200);
    editor->setShortcuts(ShortcutManager::instance().shortcuts(id));
    editor->setDefaultShortcuts(ShortcutManager::defaultShortcuts(id));
    popup->setContent(editor);

    connect(editor, &ShortcutEditor::accepted, popup, [popup, editor, id] {
        auto& manager = ShortcutManager::instance();
        const auto edited = editor->shortcuts();
        if (edited == manager.shortcuts(id)) {
            popup->close(); // unchanged — nothing to write
            return;
        }
        if (edited == ShortcutManager::defaultShortcuts(id)) {
            manager.resetShortcut(id); // user rebuilt the defaults — drop the override
        } else {
            manager.setShortcut(id, edited);
        }
        manager.save();
        popup->close();
    });
    connect(editor, &ShortcutEditor::resetRequested, popup, [popup, id] {
        auto& manager = ShortcutManager::instance();
        manager.resetShortcut(id);
        manager.save();
        popup->close();
    });
    connect(editor, &ShortcutEditor::canceled, popup, &QWidget::close);

    // Anchor just below the cell that was double-clicked.
    const auto cell = _ui->treeView->visualRect(index);
    popup->showAtGlobalPos(_ui->treeView->viewport()->mapToGlobal(cell.bottomLeft()) + QPoint(0, 1));
}

} // namespace Linea::UI
