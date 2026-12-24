// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * TODO: insert short description here
 *//*
 * Authors: see git history
 *
 * Copyright (C) 2018 Authors
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "repr-sorting.h"

#include "util/forward-pointer-iterator.h" // for ForwardPointerIterator
#include "util/longest-common-suffix.h"    // for nearest_common_ancestor
#include "xml/node-iterators.h"            // for NodeParentIteratorStrategy
#include "xml/node.h"                      // for Node, NodeType

const Linea::XML::Node* lowest_common_ancestor(const Linea::XML::Node* a, const Linea::XML::Node* b) {
    auto ancestor =
        Linea::Algorithms::nearest_common_ancestor<Linea::XML::NodeConstParentIterator>(a, b, nullptr);

    if (ancestor && ancestor->type() != Linea::XML::NodeType::DOCUMENT_NODE) {
        return ancestor;
    }

    return nullptr;
}

Linea::XML::Node* lowest_common_ancestor(Linea::XML::Node* a, Linea::XML::Node* b) {
    return const_cast<Linea::XML::Node*>(
        lowest_common_ancestor(const_cast<const Linea::XML::Node*>(a), const_cast<const Linea::XML::Node*>(b)));
}

bool is_descendant_of(const Linea::XML::Node* descendant, const Linea::XML::Node* ancestor) {
    while (true) {
        if (!descendant) {
            return false;
        } else if (descendant == ancestor) {
            return true;
        } else {
            descendant = descendant->parent();
        }
    }
}

const Linea::XML::Node* find_containing_child(const Linea::XML::Node* descendant,
                                                 const Linea::XML::Node* ancestor) {
    while (true) {
        if (!descendant) {
            return nullptr;
        }
        auto parent = descendant->parent();
        if (parent == ancestor) {
            return descendant;
        }
        descendant = parent;
    }
}

Linea::XML::Node* find_containing_child(Linea::XML::Node* descendant, Linea::XML::Node* ancestor) {
    return const_cast<Linea::XML::Node*>(find_containing_child(const_cast<const Linea::XML::Node*>(descendant),
                                                                  const_cast<const Linea::XML::Node*>(ancestor)));
}
