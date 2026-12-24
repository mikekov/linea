// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * TODO: insert short description here
 *//*
 * Authors: see git history
 *
 * Copyright (C) 2018 Authors
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */
#include "xml/croco-node-iface.h"

#include <cstring>
#include <string>
#include <glib.h>

#include "xml/node.h"

static const char* local_part(const char* const qname) {
    const char* ret = std::strrchr(qname, ':');
    if (ret)
        return ++ret;
    else
        return qname;
}

namespace Inkscape {
namespace XML {

extern "C" {

static CRXMLNodePtr get_parent(CRXMLNodePtr n) {
    return static_cast<const Node*>(n)->parent();
}
static CRXMLNodePtr get_first_child(CRXMLNodePtr n) {
    return static_cast<const Node*>(n)->firstChild();
}
static CRXMLNodePtr get_next(CRXMLNodePtr n) {
    return static_cast<const Node*>(n)->next();
}

static CRXMLNodePtr get_prev(CRXMLNodePtr cn) {
    const Node* n = static_cast<const Node*>(cn);
    const unsigned n_pos = n->position();
    if (n_pos) {
        return n->parent()->nthChild(n_pos - 1);
    } else {
        return nullptr;
    }
}

static char* get_attr(CRXMLNodePtr n, const char* a) {
    return g_strdup(static_cast<const Node*>(n)->attribute(a).data());
}

static const char* get_local_name(CRXMLNodePtr n) {
    return local_part(static_cast<const Node*>(n)->name());
}
static gboolean is_element_node(CRXMLNodePtr n) {
    return static_cast<const Node*>(n)->type() == NodeType::ELEMENT_NODE;
}
}

/**
 * Interface for XML nodes used by libcroco.
 *
 * This structure defines operations on Inkscape::XML::Node used by the libcroco
 * CSS parsing library.
 */
const CRNodeIface croco_node_iface = {get_parent,     get_first_child, get_next, get_prev,
                                      get_local_name, get_attr,        g_free,   is_element_node};

} // namespace XML
} // namespace Inkscape
