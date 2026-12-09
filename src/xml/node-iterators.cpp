// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Node iterators
 *
 * Copyright (C) 2004 MenTaLguY
 */

#include "node-iterators.h"

#include "xml/node.h"

namespace Inkscape {
namespace XML {

const Node* NodeSiblingIteratorStrategy::next(const Node* node) {
    return node ? node->next() : nullptr;
}

const Node* NodeParentIteratorStrategy::next(const Node* node) {
    return node ? node->parent() : nullptr;
}

} // namespace XML
} // namespace Inkscape
