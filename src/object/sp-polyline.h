// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * TODO: insert short description here
 *//*
 * Authors: see git history
 *
 * Copyright (C) 2018 Authors
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */
#ifndef SEEN_SP_POLYLINE_H
#define SEEN_SP_POLYLINE_H

#include "sp-shape.h"

class SPPolyLine final : public SPShape {
public:
    SPPolyLine();
    ~SPPolyLine() override;
    int tag() const override { return tag_of<decltype(*this)>; }

    void build(SPDocument* doc, Linea::XML::Node* repr) override;
    void set(SPAttr key, const char* value) override;
    Linea::XML::Node* write(Linea::XML::Document* xml_doc, Linea::XML::Node* repr,
                               unsigned int flags) override;

    Linea::Util::NullableString typeName() const override;
    char* description() const override;
};

#endif // SEEN_SP_POLYLINE_H
