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

namespace Inkscape::XML {
class Node;
}

Inkscape::XML::Node* lowest_common_ancestor(Inkscape::XML::Node* a, Inkscape::XML::Node* b);
const Inkscape::XML::Node* lowest_common_ancestor(const Inkscape::XML::Node* a, const Inkscape::XML::Node* b);

bool is_descendant_of(const Inkscape::XML::Node* descendant, const Inkscape::XML::Node* ancestor);

/**
 * Returns the child of \a ancestor that contains \a descendant, or nullptr if none exists.
 * If either \a ancestor or \a descendant is null, then nullptr is returned.
 */
Inkscape::XML::Node* find_containing_child(Inkscape::XML::Node* descendant, Inkscape::XML::Node* ancestor);
const Inkscape::XML::Node* find_containing_child(const Inkscape::XML::Node* descendant,
                                                 const Inkscape::XML::Node* ancestor);

#endif // SEEN_XML_REPR_SOTRING_H
