// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * TODO: insert short description here
 *//*
 * Authors: see git history
 *
 * Copyright (C) 2011 Authors
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */
/** @file
 * @brief Some functions relevant to sorting reprs by position within a document.
 */

#ifndef SEEN_XML_REPR_SORTING_H
#define SEEN_XML_REPR_SORTING_H

namespace Linea::XML {
class Node;
}

Linea::XML::Node* lowest_common_ancestor(Linea::XML::Node* a, Linea::XML::Node* b);
const Linea::XML::Node* lowest_common_ancestor(const Linea::XML::Node* a, const Linea::XML::Node* b);

bool is_descendant_of(const Linea::XML::Node* descendant, const Linea::XML::Node* ancestor);

/**
 * Returns the child of \a ancestor that contains \a descendant, or nullptr if none exists.
 * If either \a ancestor or \a descendant is null, then nullptr is returned.
 */
Linea::XML::Node* find_containing_child(Linea::XML::Node* descendant, Linea::XML::Node* ancestor);
const Linea::XML::Node* find_containing_child(const Linea::XML::Node* descendant,
                                                 const Linea::XML::Node* ancestor);

#endif // SEEN_XML_REPR_SOTRING_H
