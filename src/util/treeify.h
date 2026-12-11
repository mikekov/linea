// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef INKSCAPE_UTIL_TREEIFY_H
#define INKSCAPE_UTIL_TREEIFY_H

#include <functional>
#include <vector>

namespace Inkscape::Util {

struct TreeifyResult {
    std::vector<int> preorder;     ///< The preorder traversal of the nodes, a permutation of {0, ..., N - 1}.
    std::vector<int> num_children; ///< For each node, the number of direct children.
};

/**
 * Given a collection of nodes 0 ... N - 1 and a containment function,
 * attempt to organise the nodes into a tree (or forest) such that
 * contains(i, j) is true precisely when i is an ancestor of j.
 */
TreeifyResult treeify(int N, const std::function<bool(int, int)>& contains);

} // namespace Inkscape::Util

#endif // INKSCAPE_UTIL_TREEIFY_H
