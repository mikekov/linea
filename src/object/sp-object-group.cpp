// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Abstract base class for non-item groups
 *
 * Authors:
 *   Lauris Kaplinski <lauris@kaplinski.com>
 *   Jon A. Cruz <jon@joncruz.org>
 *   Abhishek Sharma
 *
 * Copyright (C) 1999-2003 Authors
 * Copyright (C) 2001-2002 Ximian, Inc.
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "sp-object-group.h"

#include "object/sp-object.h" // for SPObject, SP_OBJ...
#include "xml/document.h"     // for Document
#include "xml/node.h"         // for Node

SPObjectGroup::SPObjectGroup()
    : SPObject() {}

SPObjectGroup::~SPObjectGroup() = default;

void SPObjectGroup::child_added(Linea::XML::Node* child, Linea::XML::Node* ref) {
    SPObject::child_added(child, ref);

    this->requestModified(SP_OBJECT_MODIFIED_FLAG);
}

void SPObjectGroup::remove_child(Linea::XML::Node* child) {
    SPObject::remove_child(child);

    this->requestModified(SP_OBJECT_MODIFIED_FLAG);
}

void SPObjectGroup::order_changed(Linea::XML::Node* child, Linea::XML::Node* old_ref,
                                  Linea::XML::Node* new_ref) {
    SPObject::order_changed(child, old_ref, new_ref);

    this->requestModified(SP_OBJECT_MODIFIED_FLAG);
}

Linea::XML::Node* SPObjectGroup::write(Linea::XML::Document* xml_doc, Linea::XML::Node* repr, guint flags) {
    if (flags & SP_OBJECT_WRITE_BUILD) {
        if (!repr) {
            repr = xml_doc->createElement("svg:g");
        }

        std::vector<Linea::XML::Node*> l;
        for (auto& child : children) {
            Linea::XML::Node* crepr = child.updateRepr(xml_doc, nullptr, flags);

            if (crepr) {
                l.push_back(crepr);
            }
        }
        for (auto i = l.rbegin(); i != l.rend(); ++i) {
            repr->addChild(*i, nullptr);
            Linea::GC::release(*i);
        }
    } else {
        for (auto& child : children) {
            child.updateRepr(flags);
        }
    }

    SPObject::write(xml_doc, repr, flags);

    return repr;
}
