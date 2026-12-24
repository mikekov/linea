// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * TODO: insert short description here
 *//*
 * Authors: see git history
 *
 * Copyright (C) 2018 Authors
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */
#ifndef LINEA_SP_STYLE_ELEM_H
#define LINEA_SP_STYLE_ELEM_H

#include <memory>
#include <vector>

#include "3rdparty/libcroco/src/cr-statement.h"
#include "media.h"
#include "sp-object.h"
#include "xml/node-observer.h"

class SPStyleElem;

class SPStyleElemNodeObserver : public Linea::XML::NodeObserver {
    friend class SPStyleElem;
    ~SPStyleElemNodeObserver() override = default; // can only exist as a direct base of SPStyleElem

    void notifyChildAdded(Linea::XML::Node&, Linea::XML::Node&, Linea::XML::Node*) final;
    void notifyChildRemoved(Linea::XML::Node&, Linea::XML::Node&, Linea::XML::Node*) final;
    void notifyChildOrderChanged(Linea::XML::Node&, Linea::XML::Node&, Linea::XML::Node*,
                                 Linea::XML::Node*) final;
};

class SPStyleElemTextNodeObserver : public Linea::XML::NodeObserver {
    friend class SPStyleElem;
    ~SPStyleElemTextNodeObserver() override = default; // can only exist as a direct base of SPStyleElem

    void notifyContentChanged(Linea::XML::Node&, Linea::Util::ptr_shared, Linea::Util::ptr_shared) final;
};

class SPStyleElem final
    : public SPObject
    , private SPStyleElemNodeObserver
    , private SPStyleElemTextNodeObserver {
public:
    SPStyleElem();
    ~SPStyleElem() override;
    int tag() const override { return tag_of<decltype(*this)>; }

    // Container for the libcroco style sheet instance created on load.
    CRStyleSheet* style_sheet{nullptr};

    Media media;
    bool is_css{false};

    std::vector<std::unique_ptr<SPStyle>> get_styles() const;

    void build(SPDocument* doc, Linea::XML::Node* repr) override;
    void set(SPAttr key, const char* value) override;
    void read_content() override;
    void release() override;

    Linea::XML::Node* write(Linea::XML::Document* doc, Linea::XML::Node* repr, unsigned int flags) override;

private:
    SPStyleElemNodeObserver& nodeObserver() { return *this; }
    SPStyleElemTextNodeObserver& textNodeObserver() { return *this; }

    // for static_casts
    friend SPStyleElemNodeObserver;
    friend SPStyleElemTextNodeObserver;
};

#endif /* !LINEA_SP_STYLE_ELEM_H */
