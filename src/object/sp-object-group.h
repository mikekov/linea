// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef SEEN_SP_OBJECTGROUP_H
#define SEEN_SP_OBJECTGROUP_H

/*
 * Abstract base class for non-item groups
 *
 * Author:
 *   Lauris Kaplinski <lauris@kaplinski.com>
 *   Abhishek Sharma
 *
 * Copyright (C) 1999-2003 Authors
 * Copyright (C) 2001-2002 Ximian, Inc.
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "sp-object.h"

class SPObjectGroup : public SPObject {
public:
    SPObjectGroup();
    ~SPObjectGroup() override;
    int tag() const override { return tag_of<decltype(*this)>; }

protected:
    void child_added(Linea::XML::Node* child, Linea::XML::Node* ref) override;
    void remove_child(Linea::XML::Node* child) override;

    void order_changed(Linea::XML::Node* child, Linea::XML::Node* old, Linea::XML::Node* new_repr) override;

    Linea::XML::Node* write(Linea::XML::Document* xml_doc, Linea::XML::Node* repr,
                               unsigned int flags) override;
};

#endif // SEEN_SP_OBJECTGROUP_H
