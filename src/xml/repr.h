// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * @brief C facade to Linea::XML::Node
 */
/* Authors:
 *   Lauris Kaplinski <lauris@kaplinski.com>
 *   Jon A. Cruz <jon@joncruz.org>
 *
 * Copyright (C) 1999-2002 authors
 * Copyright (C) 2000-2002 Ximian, Inc.
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef SEEN_SP_REPR_H
#define SEEN_SP_REPR_H

#include <vector>
#include <glibmm/quark.h>

#include "xml/document.h"
#include "xml/node.h"

#define SP_SODIPODI_NS_URI "http://sodipodi.sourceforge.net/DTD/sodipodi-0.dtd"
#define SP_BROKEN_SODIPODI_NS_URI "http://inkscape.sourceforge.net/DTD/sodipodi-0.dtd"
#define SP_INKSCAPE_NS_URI "http://www.inkscape.org/namespaces/inkscape"
#define SP_XLINK_NS_URI "http://www.w3.org/1999/xlink"
#define SP_SVG_NS_URI "http://www.w3.org/2000/svg"
#define SP_RDF_NS_URI "http://www.w3.org/1999/02/22-rdf-syntax-ns#"
#define SP_CC_NS_URI "http://creativecommons.org/ns#"
#define SP_OLD_CC_NS_URI "http://web.resource.org/cc/"
#define SP_DC_NS_URI "http://purl.org/dc/elements/1.1/"

class SPCSSAttr;
class SVGLength;

namespace Linea {
namespace IO {
class Writer;
} // namespace IO
} // namespace Linea

namespace Geom {
class Point;
}

/* SPXMLNs */
const char* sp_xml_ns_uri_prefix(const char* uri, const char* suggested);
const char* sp_xml_ns_prefix_uri(const char* prefix);

Linea::XML::Document* sp_repr_document_new(const char* rootname);

/* IO */

Linea::XML::Document* sp_repr_read_file(const char* filename, const char* default_ns, bool xinclude = false);
Linea::XML::Document* sp_repr_read_mem(const char* buffer, int length, const char* default_ns);
void sp_repr_write_stream(Linea::XML::Node* repr, Linea::IO::Writer& out, int indent_level, bool add_whitespace,
                          Glib::QueryQuark elide_prefix, int inlineattrs, int indent,
                          const char* old_href_base = nullptr, const char* new_href_base = nullptr);
Glib::ustring sp_repr_write_buf(Linea::XML::Node* repr, int indent_level, bool add_whitespace,
                                Glib::QueryQuark elide_prefix, int inlineattrs, int indent,
                                const char* old_href_base = nullptr, const char* new_href_base = nullptr);
Linea::XML::Document* sp_repr_read_buf(const Glib::ustring& buf, const char* default_ns);
Glib::ustring sp_repr_save_buf(Linea::XML::Document* doc);

// TODO convert to std::string
void sp_repr_save_stream(Linea::XML::Document* doc, FILE* to_file, const char* default_ns = nullptr,
                         bool compress = false, const char* old_href_base = nullptr,
                         const char* new_href_base = nullptr);

bool sp_repr_save_file(Linea::XML::Document* doc, const char* filename, const char* default_ns = nullptr);
bool sp_repr_save_rebased_file(Linea::XML::Document* doc, const char* filename_utf8, const char* default_ns,
                               const char* old_base, const char* new_base_filename);

/* CSS stuff */

SPCSSAttr* sp_repr_css_attr_new();
void sp_repr_css_attr_unref(SPCSSAttr* css);
SPCSSAttr* sp_repr_css_attr(const Linea::XML::Node* repr, const char* attr);
SPCSSAttr* sp_repr_css_attr_inherited(const Linea::XML::Node* repr, const char* attr);
SPCSSAttr* sp_repr_css_attr_unset_all(SPCSSAttr* css);
void intrusive_ptr_add_ref(SPCSSAttr* css);
void intrusive_ptr_release(SPCSSAttr* css);

const char* sp_repr_css_property(SPCSSAttr* css, const char* name, const char* defval);
Glib::ustring sp_repr_css_property(SPCSSAttr* css, const Glib::ustring& name, const Glib::ustring& defval);
void sp_repr_css_set_property(SPCSSAttr* css, const char* name, const char* value);
void sp_repr_css_unset_property(SPCSSAttr* css, const char* name);
bool sp_repr_css_property_is_unset(SPCSSAttr* css, const char* name);
double sp_repr_css_double_property(SPCSSAttr* css, const char* name, double defval);
void sp_repr_css_set_property_double(SPCSSAttr* css, const char* name, double value);
void sp_repr_css_set_property_string(SPCSSAttr* css, const char* name, const std::string& value);

void sp_repr_css_write_string(SPCSSAttr* css, Glib::ustring& str);
void sp_repr_css_set(Linea::XML::Node* repr, SPCSSAttr* css, const char* key);
void sp_repr_css_merge(SPCSSAttr* dst, const SPCSSAttr* src);
void sp_repr_css_attr_add_from_string(SPCSSAttr* css, const char* data);
void sp_repr_css_change(Linea::XML::Node* repr, SPCSSAttr* css, const char* key);
void sp_repr_css_change_recursive(Linea::XML::Node* repr, SPCSSAttr* css, const char* key);
void sp_repr_css_print(SPCSSAttr* css);

/* Utility finctions */
/// Remove \a repr from children of its parent node.
inline void sp_repr_unparent(Linea::XML::Node* repr) {
    if (repr) {
        Linea::XML::Node* parent = repr->parent();
        if (parent) {
            parent->removeChild(repr);
        }
    }
}

bool sp_repr_is_meta_element(const Linea::XML::Node* node);

// c++-style comparison : returns (bool)(a<b)
int sp_repr_compare_position(const Linea::XML::Node* first, const Linea::XML::Node* second);
bool sp_repr_compare_position_bool(const Linea::XML::Node* first, const Linea::XML::Node* second);

// Searching
/**
 * @brief Find an element node with the given name.
 *
 * This function searches the descendants of the specified node depth-first for
 * the first XML node with the specified name.
 *
 * @param repr The node to start from
 * @param name The name of the element node to find
 * @param maxdepth Maximum search depth, or -1 for an unlimited depth
 * @return  A pointer to the matching Linea::XML::Node
 * @relatesalso Linea::XML::Node
 */
Linea::XML::Node* sp_repr_lookup_name(Linea::XML::Node* repr, const char* name, int maxdepth = -1);

const Linea::XML::Node* sp_repr_lookup_name(const Linea::XML::Node* repr, const char* name, int maxdepth = -1);

Glib::ustring sp_repr_lookup_content(const Linea::XML::Node* repr, const gchar* name, Glib::ustring otherwise = {});

// Returns the concatenation of the content of the text children of the specified node.
Glib::ustring sp_repr_text_content(const Linea::XML::Node* repr);

std::vector<const Linea::XML::Node*> sp_repr_lookup_name_many(const Linea::XML::Node* repr, const char* name,
                                                                 int maxdepth = -1);

// Find an element node using an unique attribute.
Linea::XML::Node* sp_repr_lookup_child(Linea::XML::Node* repr, const char* key, const char* value);

// Find an element node using an unique attribute recursively.
Linea::XML::Node* sp_repr_lookup_descendant(Linea::XML::Node* repr, const char* key, const char* value);

const Linea::XML::Node* sp_repr_lookup_descendant(const Linea::XML::Node* repr, const char* key,
                                                     const char* value);

// Find element nodes using a property value.
std::vector<Linea::XML::Node*> sp_repr_lookup_property_many(Linea::XML::Node* repr, const Glib::ustring& property,
                                                               const Glib::ustring& value, int maxdepth = -1);

inline Linea::XML::Node* sp_repr_document_first_child(const Linea::XML::Document* doc) {
    return const_cast<Linea::XML::Node*>(doc->firstChild());
}

inline bool sp_repr_is_def(const Linea::XML::Node* node) {
    return node->parent() != nullptr && g_strcmp0("svg:defs", node->parent()->name()) == 0;
}

inline bool sp_repr_is_layer(const Linea::XML::Node* node) {
    return node->attribute("inkscape:groupmode") == "layer";
}

/**
 * @brief Visit all descendants recursively.
 *
 * Traverse all descendants of node and call visitor on it.
 * Stop descending when visitor returns false
 *
 * @param node The root node to start visiting
 * @param visitor The visitor lambda (Node *) -> bool
 *                If visitor returns false child nodes of current node are not visited.
 * @relatesalso Linea::XML::Node
 */
template <typename Visitor>
void sp_repr_visit_descendants(Linea::XML::Node* node, Visitor visitor) {
    if (!visitor(node)) {
        return;
    }
    for (Linea::XML::Node* child = node->firstChild(); child != nullptr; child = child->next()) {
        sp_repr_visit_descendants(child, visitor);
    }
}

/**
 * @brief Visit descendants of 2 nodes in parallel.
 * The assumption is that one a and b trees are the same in terms of structure (like one is
 * a duplicate of the other).
 *
 * @param a first node tree root
 * @param b second node tree root
 * @param visitor The visitor lambda (Node *, Node *) -> bool
 *                If visitor returns false child nodes are not visited.
 * @relatesalso Linea::XML::Node
 */
template <typename Visitor>
void sp_repr_visit_descendants(Linea::XML::Node* a, Linea::XML::Node* b, Visitor visitor) {
    if (!visitor(a, b)) {
        return;
    }
    for (Linea::XML::Node *ac = a->firstChild(), *bc = b->firstChild(); ac != nullptr && bc != nullptr;
         ac = ac->next(), bc = bc->next()) {
        sp_repr_visit_descendants(ac, bc, visitor);
    }
}

#endif // SEEN_SP_REPR_H
