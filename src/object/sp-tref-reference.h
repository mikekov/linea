// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef SEEN_SP_TREF_REFERENCE_H
#define SEEN_SP_TREF_REFERENCE_H

/*
 * The reference corresponding to href of <tref> element.
 *
 * This file was created based on sp-use-reference.h
 *
 * Copyright (C) 2007 Gail Banaszkiewicz
 *   Abhishek Sharma
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include <cstddef>
#include <memory>
#include <sigc++/sigc++.h>

#include "sp-item.h"
#include "uri-references.h"
#include "util/share.h"
#include "xml/node-observer.h"
#include "xml/subtree.h"

typedef unsigned int GQuark;

class SPTRefReference
    : public Linea::URIReference
    , public Linea::XML::NodeObserver {
public:
    SPTRefReference(SPObject* owner)
        : URIReference(owner) {
        updateObserver();
    }

    ~SPTRefReference() override {
        if (subtreeObserved) {
            subtreeObserved->removeObserver(*this);
        }
    }

    SPItem* getObject() const { return static_cast<SPItem*>(URIReference::getObject()); }

    void updateObserver();

    // Node Observer Functions
    void notifyChildAdded(Linea::XML::Node& node, Linea::XML::Node& child, Linea::XML::Node* prev) override;
    void notifyChildRemoved(Linea::XML::Node& node, Linea::XML::Node& child, Linea::XML::Node* prev) override;
    void notifyChildOrderChanged(Linea::XML::Node& node, Linea::XML::Node& child, Linea::XML::Node* old_prev,
                                 Linea::XML::Node* new_prev) override;
    void notifyContentChanged(Linea::XML::Node& node, Linea::Util::ptr_shared old_content,
                              Linea::Util::ptr_shared new_content) override;
    void notifyAttributeChanged(Linea::XML::Node& node, GQuark name, Linea::Util::ptr_shared old_value,
                                Linea::Util::ptr_shared new_value) override;

protected:
    bool _acceptObject(SPObject* obj) const override;

    std::unique_ptr<Linea::XML::Subtree> subtreeObserved;
};

#endif // !SEEN_SP_TREF_REFERENCE_H
