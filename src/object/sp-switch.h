// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef SEEN_SP_SWITCH_H
#define SEEN_SP_SWITCH_H

/*
 * SVG <switch> implementation
 *
 * Authors:
 *   Andrius R. <knutux@gmail.com>
 *
 * Copyright (C) 2006 authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include <cstddef>
#include <sigc++/connection.h>

#include "sp-item-group.h"

class SPSwitch final : public SPGroup {
public:
    SPSwitch();
    ~SPSwitch() override;
    int tag() const override { return tag_of<decltype(*this)>; }

    void resetChildEvaluated() { _reevaluate(); }

    std::vector<SPObject*> _childList(bool add_ref, SPObject::Action action);
    void _showChildren(Linea::Drawing& drawing, Linea::DrawingItem* ai, unsigned int key,
                       unsigned int flags) override;

    SPObject* _evaluateFirst();
    void _reevaluate(bool add_to_arena = false);
    static void _releaseItem(SPObject* obj, SPSwitch* selection);
    void _releaseLastItem(SPObject* obj);

    SPObject* _cached_item;
    sigc::connection _release_connection;

    void child_added(Linea::XML::Node* child, Linea::XML::Node* ref) override;
    void remove_child(Linea::XML::Node* child) override;
    void order_changed(Linea::XML::Node* child, Linea::XML::Node* old_ref, Linea::XML::Node* new_ref) override;
    Linea::Util::NullableString typeName() const override;
    Linea::Util::NullableString displayName() const override;
    gchar* description() const override;
};

#endif
