// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * @brief Helper functions for XML nodes
 *//*
 * Authors:
 *   see git history
 *   Unknown author
 *   Krzysztof Kosiński <tweenk.pl@gmail.com> (documentation)
 *
 * Copyright (C) 2018 Authors
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef SEEN_XML_NODE_FNS_H
#define SEEN_XML_NODE_FNS_H

#include "xml/node.h"

namespace Inkscape {
namespace XML {

bool id_permitted(const Node* node);

//@{
/**
 * @brief Get the next node in sibling order
 * @param node The origin node
 * @return The next node in sibling order
 * @relates Inkscape::XML::Node
 */
inline Node* next_node(Node* node) {
    return (node ? node->next() : nullptr);
}
inline const Node* next_node(const Node* node) {
    return (node ? node->next() : nullptr);
}
//@}

//@{
/**
 * @brief Get the previous node in sibling order
 *
 * This method, unlike Node::next(), is a linear search over the children of @c node's parent.
 * The return value is NULL when the node has no parent or is first in the sibling order.
 *
 * @param node The origin node
 * @return The previous node in sibling order, or NULL
 * @relates Inkscape::XML::Node
 */
Node* previous_node(Node* node);
inline const Node* previous_node(const Node* node) {
    return previous_node(const_cast<Node*>(node));
}
//@}

//@{
/**
 * @brief Get the node's parent
 * @param node The origin node
 * @return The node's parent
 * @relates Inkscape::XML::Node
 */
inline Node* parent_node(Node* node) {
    return (node ? node->parent() : nullptr);
}
inline const Node* parent_node(const Node* node) {
    return (node ? node->parent() : nullptr);
}
//@}

} // namespace XML
} // namespace Inkscape

#endif /* !SEEN_XML_NODE_FNS_H */
