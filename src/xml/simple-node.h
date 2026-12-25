// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * GC-managed XML node implementation
 *//*
 * Authors: see git history
 *
 * Copyright (C) 2018 Authors
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef SEEN_LINEA_XML_NODE_H
#error  You have included xml/simple-node.h in your document, which is an implementation.  Chances are that you want xml/node.h.  Please fix that.
#endif

#ifndef SEEN_LINEA_XML_SIMPLE_NODE_H
#define SEEN_LINEA_XML_SIMPLE_NODE_H

#include <cassert>
#include <iostream>
#include <vector>

#include "xml/attribute-record.h"
#include "xml/composite-node-observer.h"
#include "xml/node.h"

namespace Linea {

namespace XML {

/**
 * @brief Default implementation of the XML node stored in memory.
 *
 * @see Linea::XML::Node
 */
class SimpleNode
    : virtual public Node
    , public Linea::GC::Managed<> {
public:
    Linea::Util::NullableString name() const override;
    int code() const override { return _name; }
    void setCodeUnsafe(int code) override;

    Document* document() override { return _document; }
    const Document* document() const override { return const_cast<SimpleNode*>(this)->document(); }

    Node* root() override;
    const Node* root() const override { return const_cast<SimpleNode*>(this)->root(); }

    Node* parent() override { return _parent; }
    const Node* parent() const override { return _parent; }

    Node* next() override { return _next; }
    const Node* next() const override { return _next; }
    Node* prev() override { return _prev; }
    const Node* prev() const override { return _prev; }

    Node* firstChild() override { return _first_child; }
    const Node* firstChild() const override { return _first_child; }
    Node* lastChild() override { return _last_child; }
    const Node* lastChild() const override { return _last_child; }

    unsigned childCount() const override { return _child_count; }
    Node* nthChild(unsigned index) override;
    const Node* nthChild(unsigned index) const override { return const_cast<SimpleNode*>(this)->nthChild(index); }

    void addChild(Node* child, Node* ref) override;
    void appendChild(Node* child) override { SimpleNode::addChild(child, _last_child); }
    void removeChild(Node* child) override;
    void changeOrder(Node* child, Node* ref) override;

    unsigned position() const override;
    void setPosition(int pos) override;

    Linea::Util::NullableString attribute(const char* key) const override;
    bool matchAttributeName(const char* partial_name) const override;

    Linea::Util::NullableString content() const override;
    void setContent(const char* value) override;

    void cleanOriginal(Node* source, const gchar* key) override;
    bool equal(const Node* other, bool recursive, bool skip_ids = false) override;
    void mergeFrom(const Node* source, const char* key, bool replace_mismatched = false, bool clean = false) override;

    const AttributeVector& attributeList() const override { return _attributes; }

    void synthesizeEvents(NodeObserver& observer) override;

    void addObserver(NodeObserver& observer) override { _observers.add(observer); }
    void removeObserver(NodeObserver& observer) override { _observers.remove(observer); }

    void addSubtreeObserver(NodeObserver& observer) override { _subtree_observers.add(observer); }
    void removeSubtreeObserver(NodeObserver& observer) override { _subtree_observers.remove(observer); }

    void recursivePrintTree(unsigned level = 0) override;

protected:
    SimpleNode(int code, Document* document);
    SimpleNode(const SimpleNode& repr, Document* document);

    void setAttributeImpl(const char* key, const char* value) override;

private:
    void operator = (const Node&); // no assign

    void _setParent(SimpleNode* parent);
    unsigned _childPosition(const SimpleNode& child) const;

    SimpleNode* _parent;
    SimpleNode* _next;
    SimpleNode* _prev;
    Document* _document;
    mutable unsigned _cached_position;

    int _name;

    AttributeVector _attributes;

    Linea::Util::ptr_shared _content;

    unsigned _child_count{0};
    mutable bool _cached_positions_valid{false};
    SimpleNode* _first_child;
    SimpleNode* _last_child;

    CompositeNodeObserver _observers;
    CompositeNodeObserver _subtree_observers;
};

} // namespace XML

} // namespace Linea

#endif
