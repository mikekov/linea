// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * A Qt model for the XML tree.
 *
 * Authors:
 *   Mike Kowalski
 *
 * Copyright (C) 2025 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "xml-tree-model.h"

#include <QMimeData>
#include <QTreeView>
#include <cassert>
#include <cstring>
#include <functional>

#include "document.h"
#include "object/sp-defs.h"
#include "object/sp-glyph.h"
#include "object/sp-item-group.h"
#include "object/sp-mask.h"
#include "object/sp-pattern.h"
#include "object/sp-root.h"
#include "object/sp-text.h"
#include "object/sp-tspan.h"
#include "xml/node-observer.h"
#include "xml/simple-node.h"

namespace Linea::UI {

/************ XmlTreeItem ************/

XmlTreeItem::XmlTreeItem(Linea::XML::Node* node, XmlTreeItem* parent)
    : _node(node)
    , _parent(parent) {}

XmlTreeItem::~XmlTreeItem() = default;

int XmlTreeItem::row() const {
    if (!_parent) {
        return 0;
    }
    const auto& siblings = _parent->_children;
    for (size_t i = 0; i < siblings.size(); ++i) {
        if (siblings[i].get() == this) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

void XmlTreeItem::addChild(std::unique_ptr<XmlTreeItem> child) {
    _children.push_back(std::move(child));
}

void XmlTreeItem::insertChild(int row, std::unique_ptr<XmlTreeItem> child) {
    if (row < 0 || static_cast<size_t>(row) > _children.size()) {
        row = static_cast<int>(_children.size());
    }
    _children.insert(_children.begin() + row, std::move(child));
}

std::unique_ptr<XmlTreeItem> XmlTreeItem::removeChild(int row) {
    if (row < 0 || static_cast<size_t>(row) >= _children.size()) {
        return nullptr;
    }
    auto child = std::move(_children[row]);
    _children.erase(_children.begin() + row);
    return child;
}

void XmlTreeItem::clearChildren() {
    _children.clear();
}

/************ NodeWatcher ************/

class NodeWatcher : public Linea::XML::NodeObserver {
public:
    NodeWatcher() = delete;
    NodeWatcher(XmlTreeModel* model, XmlTreeItem* item);
    ~NodeWatcher() override;

    // Create child items and their watchers for a lazily-expanded item.
    void materializeChildren();

private:
    void updateRow();
    void addChild(Linea::XML::Node* child, Linea::XML::Node* prev);
    void removeChild(Linea::XML::Node* child);
    void moveChild(Linea::XML::Node* child, Linea::XML::Node* prev);
    XmlTreeItem* findChildItem(Linea::XML::Node* node) const;

    // NodeObserver interface
    void notifyChildAdded(Linea::XML::Node& node, Linea::XML::Node& child, Linea::XML::Node* prev) override {
        assert(_item->node() == &node);
        addChild(&child, prev);
    }

    void notifyChildRemoved(Linea::XML::Node& node, Linea::XML::Node& child, Linea::XML::Node*) override {
        assert(_item->node() == &node);
        removeChild(&child);
    }

    void notifyChildOrderChanged(Linea::XML::Node& parent, Linea::XML::Node& child,
                                 Linea::XML::Node* /* old parent */, Linea::XML::Node* new_prev) override {
        assert(_item->node() == &parent);
        moveChild(&child, new_prev);
    }

    void notifyContentChanged(Linea::XML::Node& /* node */, Linea::Util::ptr_shared /* old_content */,
                              Linea::Util::ptr_shared /* new_content */) override {
        updateRow();
    }

    void notifyAttributeChanged(Linea::XML::Node& node, GQuark key, Linea::Util::ptr_shared,
                                Linea::Util::ptr_shared) override {
        // Only worry about 'id' or 'inkscape::label' changes
        const auto attribute = g_quark_to_string(key);
        if (std::strcmp(attribute, "id") == 0 || std::strcmp(attribute, "inkscape:label") == 0) {
            updateRow();
        }
    }

    void notifyElementNameChanged(Linea::XML::Node& /* node */, GQuark /* old_code */,
                                  GQuark /* new_code */) override {
        updateRow();
    }

    XmlTreeModel* _model;
    XmlTreeItem* _item;
    std::unordered_map<Linea::XML::Node*, std::unique_ptr<NodeWatcher>> _childWatchers;
};

NodeWatcher::NodeWatcher(XmlTreeModel* model, XmlTreeItem* item)
    : _model(model)
    , _item(item) {
    auto* node = item->node();
    assert(node);

    node->addObserver(*this);
    item->setWatcher(this);

    // Lazily materialized items still need an observer so the dummy flag
    // tracks whether the node has children at all.
    if (!item->hasDummyChild()) {
        materializeChildren();
    }
    updateRow();
}

void NodeWatcher::materializeChildren() {
    auto node = _item->node();
    for (auto child = node->firstChild(); child != nullptr; child = child->next()) {
        auto childItem = std::make_unique<XmlTreeItem>(child, _item);
        auto childPtr = childItem.get();
        childItem->setHasDummyChild(child->firstChild() != nullptr);
        _item->addChild(std::move(childItem));
        _childWatchers[child] = std::make_unique<NodeWatcher>(_model, childPtr);
    }
}

NodeWatcher::~NodeWatcher() {
    _item->node()->removeObserver(*this);
    _item->setWatcher(nullptr);
    _childWatchers.clear();
}

void NodeWatcher::updateRow() {
    auto index = _model->indexForItem(_item);
    if (index.isValid()) {
        Q_EMIT _model->dataChanged(index, index,
                                   {Qt::DisplayRole, static_cast<int>(XmlTreeModel::PlainTextRole),
                                    static_cast<int>(XmlTreeModel::MarkupRole)});
    }
}

void NodeWatcher::addChild(Linea::XML::Node* child, Linea::XML::Node* prev) {
    // Collapsed behind a dummy placeholder: stay lazy, real children are
    // materialized when the item is expanded (XmlTreeModel::itemExpanded).
    if (_item->hasDummyChild()) {
        return;
    }

    // First child under an item that was childless when materialized: the
    // view shows no expand handle, so stay collapsed behind a dummy row.
    if (_item->children().empty()) {
        auto parentIndex = _model->indexForItem(_item);
        _model->beginInsertRows(parentIndex, 0, 0);
        _item->setHasDummyChild(true);
        _model->endInsertRows();
        return;
    }

    // Find insertion position
    int row = 0;
    if (prev) {
        for (const auto& c : _item->children()) {
            if (c->node() == prev) {
                row++;
                break;
            }
            row++;
        }
    }

    auto parentIndex = _model->indexForItem(_item);
    _model->beginInsertRows(parentIndex, row, row);

    auto childItem = std::make_unique<XmlTreeItem>(child, _item);
    auto* childPtr = childItem.get();
    childItem->setHasDummyChild(child->firstChild() != nullptr);
    _item->insertChild(row, std::move(childItem));
    _childWatchers[child] = std::make_unique<NodeWatcher>(_model, childPtr);

    _model->endInsertRows();
}

void NodeWatcher::removeChild(Linea::XML::Node* child) {
    auto it = _childWatchers.find(child);
    if (it == _childWatchers.end()) {
        // Child wasn't materialized. If the node is now empty, drop the
        // dummy placeholder so the expand handle disappears.
        if (_item->hasDummyChild() && !_item->node()->firstChild()) {
            auto parentIndex = _model->indexForItem(_item);
            _model->beginRemoveRows(parentIndex, 0, 0);
            _item->setHasDummyChild(false);
            _model->endRemoveRows();
        }
        return;
    }

    // Find the row of this child
    int row = 0;
    const auto& children = _item->children();
    for (; static_cast<size_t>(row) < children.size(); ++row) {
        if (children[row]->node() == child) {
            break;
        }
    }

    auto parentIndex = _model->indexForItem(_item);
    _model->beginRemoveRows(parentIndex, row, row);

    _childWatchers.erase(it);
    _item->removeChild(row);

    _model->endRemoveRows();
}

void NodeWatcher::moveChild(Linea::XML::Node* child, Linea::XML::Node* prev) {
    // Find current row
    int oldRow = -1;
    const auto& children = _item->children();
    for (size_t i = 0; i < children.size(); ++i) {
        if (children[i]->node() == child) {
            oldRow = static_cast<int>(i);
            break;
        }
    }
    if (oldRow < 0) {
        return;
    }

    // Calculate new row
    int newRow = 0;
    if (prev) {
        for (const auto& c : _item->children()) {
            if (c->node() == prev) {
                newRow++;
                break;
            }
            if (c->node() != child) {
                newRow++;
            }
        }
    }

    if (oldRow == newRow) {
        return;
    }

    auto parentIndex = _model->indexForItem(_item);
    // beginMoveRows expects the destination row in pre-removal coordinates;
    // newRow is post-removal, so a forward move needs one extra row.
    const int destRow = newRow > oldRow ? newRow + 1 : newRow;
    if (!_model->beginMoveRows(parentIndex, oldRow, oldRow, parentIndex, destRow)) {
        return;
    }

    // Move the child item
    auto childWatcherIt = _childWatchers.find(child);
    if (childWatcherIt == _childWatchers.end()) {
        return;
    }
    auto childWatcher = std::move(childWatcherIt->second);
    _childWatchers.erase(childWatcherIt);

    auto childItem = _item->removeChild(oldRow);
    _item->insertChild(newRow, std::move(childItem));
    _childWatchers[child] = std::move(childWatcher);

    _model->endMoveRows();
}

XmlTreeItem* NodeWatcher::findChildItem(Linea::XML::Node* node) const {
    for (const auto& child : _item->children()) {
        if (child->node() == node) {
            return child.get();
        }
    }
    return nullptr;
}

/************ XmlTreeModel ************/

XmlTreeModel::XmlTreeModel(QObject* parent)
    : QAbstractItemModel(parent) {}

XmlTreeModel::~XmlTreeModel() = default;

void XmlTreeModel::buildTree(SPDocument* document) {
    beginResetModel();

    _rootWatcher.reset();
    _rootItem.reset();
    _nodeToItem.clear();
    _document = document;

    if (!document) {
        endResetModel();
        return;
    }

    auto* root = document->getReprRoot();
    if (!root) {
        endResetModel();
        return;
    }

    _rootItem = std::make_unique<XmlTreeItem>(nullptr); // Invisible root
    auto rootChild = std::make_unique<XmlTreeItem>(root, _rootItem.get());
    auto* rootPtr = rootChild.get();
    _rootItem->addChild(std::move(rootChild));
    _rootWatcher = std::make_unique<NodeWatcher>(this, rootPtr);

    endResetModel();
}

void XmlTreeModel::setStyles(const Syntax::XMLStyles& styles) {
    _styles = styles;
    emitMarkupChanged(_rootItem.get());
}

void XmlTreeModel::emitMarkupChanged(XmlTreeItem* item) {
    if (!item) {
        return;
    }
    const auto& children = item->children();
    if (children.empty()) {
        return;
    }
    Q_EMIT dataChanged(indexForItem(children.front().get()), indexForItem(children.back().get()),
                       {static_cast<int>(MarkupRole)});
    for (const auto& child : children) {
        emitMarkupChanged(child.get());
    }
}

Linea::XML::Node* XmlTreeModel::nodeForIndex(const QModelIndex& index) const {
    if (!index.isValid()) {
        return nullptr;
    }
    auto* item = itemForIndex(index);
    return item ? item->node() : nullptr;
}

QModelIndex XmlTreeModel::indexForNode(Linea::XML::Node* node) const {
    if (!_rootItem || !node) {
        return QModelIndex();
    }

    // Find the item by traversing from root
    std::function<XmlTreeItem*(XmlTreeItem*, Linea::XML::Node*)> findNode;
    findNode = [&](XmlTreeItem* parent, Linea::XML::Node* target) -> XmlTreeItem* {
        for (const auto& child : parent->children()) {
            if (child->node() == target) {
                return child.get();
            }
            auto* found = findNode(child.get(), target);
            if (found) {
                return found;
            }
        }
        return nullptr;
    };

    // Start from the first child of root (which is the document root)
    for (const auto& child : _rootItem->children()) {
        if (child->node() == node) {
            return indexForItem(child.get());
        }
        auto* found = findNode(child.get(), node);
        if (found) {
            return indexForItem(found);
        }
    }

    return QModelIndex();
}

void XmlTreeModel::selectNode(QTreeView* view, Linea::XML::Node* node, bool edit) {
    if (!view) {
        return;
    }

    if (!node) {
        view->selectionModel()->clear();
        return;
    }

    expandToReveal(view, node);

    auto index = indexForNode(node);
    if (!index.isValid()) {
        return;
    }

    // Expand all parents
    auto parent = index.parent();
    while (parent.isValid()) {
        view->expand(parent);
        parent = parent.parent();
    }

    // Select and scroll
    view->selectionModel()->select(index, QItemSelectionModel::ClearAndSelect);
    view->scrollTo(index, QAbstractItemView::PositionAtCenter);

    if (edit) {
        view->edit(index);
    }
}

XmlTreeItem* XmlTreeModel::itemForIndex(const QModelIndex& index) const {
    if (!index.isValid()) {
        return _rootItem.get();
    }
    return static_cast<XmlTreeItem*>(index.internalPointer());
}

QModelIndex XmlTreeModel::indexForItem(XmlTreeItem* item) const {
    if (!item || item == _rootItem.get()) {
        return QModelIndex();
    }
    return createIndex(item->row(), 0, item);
}

QModelIndex XmlTreeModel::index(int row, int column, const QModelIndex& parent) const {
    if (!hasIndex(row, column, parent)) {
        return QModelIndex();
    }

    auto* parentItem = itemForIndex(parent);
    if (!parentItem || row < 0 || static_cast<size_t>(row) >= parentItem->children().size()) {
        return QModelIndex();
    }

    auto* childItem = parentItem->children()[row].get();
    return createIndex(row, column, childItem);
}

QModelIndex XmlTreeModel::parent(const QModelIndex& child) const {
    if (!child.isValid()) {
        return QModelIndex();
    }

    auto* childItem = itemForIndex(child);
    auto* parentItem = childItem->parent();

    if (!parentItem || parentItem == _rootItem.get()) {
        return QModelIndex();
    }

    return indexForItem(parentItem);
}

int XmlTreeModel::rowCount(const QModelIndex& parent) const {
    auto* parentItem = itemForIndex(parent);
    if (!parentItem) {
        return 0;
    }
    if (parentItem->hasDummyChild()) {
        return 1;
    }
    return static_cast<int>(parentItem->children().size());
}

void XmlTreeModel::itemExpanded(const QModelIndex& index) {
    auto item = itemForIndex(index);
    if (!item || !item->hasDummyChild()) {
        return;
    }

    auto parentIndex = indexForItem(item);
    beginRemoveRows(parentIndex, 0, 0);
    item->setHasDummyChild(false);
    endRemoveRows();

    if (auto watcher = item->watcher()) {
        int count = 0;
        for (auto child = item->node()->firstChild(); child; child = child->next()) {
            ++count;
        }
        if (count > 0) {
            beginInsertRows(parentIndex, 0, count - 1);
            watcher->materializeChildren();
            endInsertRows();
        }
    }
}

void XmlTreeModel::expandToReveal(QTreeView* view, Linea::XML::Node* node) {
    if (!view || !node || !_rootItem) {
        return;
    }

    // Climb to the document root, then expand down level by level; each
    // expand() materializes that level's children via itemExpanded.
    std::vector<Linea::XML::Node*> path;
    for (auto n = node; n; n = n->parent()) {
        path.push_back(n);
    }

    XmlTreeItem* item = _rootItem.get();
    bool skipped_top = false;
    for (auto it = path.rbegin(); it != path.rend(); ++it) {
        XmlTreeItem* next = nullptr;
        for (const auto& c : item->children()) {
            if (c->node() == *it) {
                next = c.get();
                break;
            }
        }
        if (!next) {
            // The chain top may be the document node, which has no item.
            if (!skipped_top) {
                skipped_top = true;
                continue;
            }
            return;
        }
        view->expand(indexForItem(next));
        item = next;
    }
}

int XmlTreeModel::columnCount(const QModelIndex&) const {
    return ColumnCount;
}

QVariant XmlTreeModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid()) {
        return QVariant();
    }

    auto* item = itemForIndex(index);
    auto* node = item->node();
    if (!node) {
        return QVariant();
    }

    using Linea::XML::NodeType;

    // Build display text
    QString plainText;
    QString markupText;
    Syntax::XMLFormatter formatter(_styles);

    switch (node->type()) {
        case NodeType::ELEMENT_NODE: {
            QString name = QString::fromUtf8(node->name().c_str());

            // Remove namespace "svg:" prefix
            if (name.startsWith("svg:")) {
                name = name.mid(4);
            }

            plainText = "<" + name;
            formatter.openTag(name);

            // Add id and label attributes
            if (auto* id = node->attribute("id").data()) {
                plainText += " id=\"" + QString::fromUtf8(id) + "\"";
                formatter.addAttribute("id", QString::fromUtf8(id));
            }
            if (auto* label = node->attribute("inkscape:label").data()) {
                plainText += " inkscape:label=\"" + QString::fromUtf8(label) + "\"";
                formatter.addAttribute("inkscape:label", QString::fromUtf8(label));
            }
            plainText += ">";
            markupText = formatter.finishTag();
            break;
        }
        case NodeType::TEXT_NODE:
        case NodeType::COMMENT_NODE:
        case NodeType::PI_NODE: {
            QString content;
            if (auto* simpleNode = dynamic_cast<Linea::XML::SimpleNode*>(node)) {
                if (simpleNode->content()) {
                    content = QString::fromUtf8(simpleNode->content().c_str());
                }
            }

            QString start, end;
            switch (node->type()) {
                case NodeType::TEXT_NODE:
                    start = end = "\"";
                    break;
                case NodeType::COMMENT_NODE:
                    start = "<!--";
                    end = "-->";
                    break;
                case NodeType::PI_NODE:
                    start = "<?";
                    end = "?>";
                    break;
                default:
                    break;
            }

            plainText = start + content + end;
            markupText = formatter.formatContent(plainText);
            break;
        }
        case NodeType::DOCUMENT_NODE:
            return QVariant();
        default:
            return QVariant();
    }

    switch (role) {
        case Qt::DisplayRole:
            return plainText;
        case PlainTextRole:
            return plainText;
        case MarkupRole:
            return markupText;
        case NodeRole:
            return QVariant::fromValue(node);
        default:
            return QVariant();
    }
}

Qt::ItemFlags XmlTreeModel::flags(const QModelIndex& index) const {
    if (!index.isValid()) {
        return Qt::NoItemFlags;
    }

    auto* item = itemForIndex(index);
    auto* node = item->node();
    if (!node) {
        return Qt::NoItemFlags;
    }

    Qt::ItemFlags f = Qt::ItemIsSelectable | Qt::ItemIsEnabled;

    // Only allow dragging for non-root, non-namedview, non-defs nodes
    if (index.parent().isValid()) {
        bool canDrag = true;
        static const GQuark CODE_sodipodi_namedview = g_quark_from_static_string("sodipodi:namedview");
        static const GQuark CODE_svg_defs = g_quark_from_static_string("svg:defs");

        if (node->code() == CODE_sodipodi_namedview || node->code() == CODE_svg_defs) {
            canDrag = false;
        }

        if (canDrag) {
            f |= Qt::ItemIsDragEnabled;
        }
    }

    f |= Qt::ItemIsDropEnabled;
    return f;
}

Qt::DropActions XmlTreeModel::supportedDropActions() const {
    return Qt::MoveAction;
}

Qt::DropActions XmlTreeModel::supportedDragActions() const {
    return Qt::MoveAction;
}

QStringList XmlTreeModel::mimeTypes() const {
    return QStringList() << "application/x-inkscape-xmlnode";
}

QMimeData* XmlTreeModel::mimeData(const QModelIndexList& indexes) const {
    if (indexes.isEmpty()) {
        return nullptr;
    }

    auto* mimeData = new QMimeData();
    auto* node = nodeForIndex(indexes.first());
    if (node) {
        mimeData->setData("application/x-inkscape-xmlnode",
                          QByteArray::fromRawData(reinterpret_cast<const char*>(&node), sizeof(node)));
    }
    return mimeData;
}

bool XmlTreeModel::dropMimeData(const QMimeData* data, Qt::DropAction action, int /*row*/, int /*column*/,
                                const QModelIndex& parent) {
    if (action != Qt::MoveAction) {
        return false;
    }

    if (!data->hasFormat("application/x-inkscape-xmlnode")) {
        return false;
    }

    QByteArray encoded = data->data("application/x-inkscape-xmlnode");
    if (encoded.size() != sizeof(Linea::XML::Node*)) {
        return false;
    }

    auto* draggedNode = *reinterpret_cast<Linea::XML::Node**>(encoded.data());
    if (!draggedNode) {
        return false;
    }

    auto* dropItem = itemForIndex(parent);
    auto* dropNode = dropItem->node();
    if (!dropNode) {
        return false;
    }

    // Only drop into element nodes
    if (dropNode->type() != Linea::XML::NodeType::ELEMENT_NODE) {
        return false;
    }

    // Check if target is a container
    auto* document = _document;
    if (!document) {
        return false;
    }

    auto* item = document->getObjectByRepr(dropNode);
    if (!item) {
        return false;
    }

    // Check if it's a valid container type
    bool isContainer = is<SPDefs>(item) || is<SPGlyph>(item) || is<SPGroup>(item) || is<SPMask>(item) ||
                       is<SPPattern>(item) || is<SPTSpan>(item) || is<SPText>(item);

    if (!isContainer) {
        return false;
    }

    // Don't drop onto self
    if (draggedNode == dropNode) {
        return false;
    }

    // Perform the move
    auto* draggedParent = draggedNode->parent();
    if (!draggedParent) {
        return false;
    }

    draggedParent->removeChild(draggedNode);
    dropNode->addChild(draggedNode, nullptr);

    return true;
}

QVariant XmlTreeModel::headerData(int /*section*/, Qt::Orientation /*orientation*/, int /*role*/) const {
    return QVariant();
}

} // namespace Linea::UI
