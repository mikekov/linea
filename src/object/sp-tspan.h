// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * TODO: insert short description here
 *//*
 * Authors: see git history
 *
 * Copyright (C) 2018 Authors
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */
#ifndef LINEA_SP_TSPAN_H
#define LINEA_SP_TSPAN_H

/*
 * tspan and textpath, based on the flowtext routines
 */

#include "sp-item.h"
#include "text-tag-attributes.h"

enum { SP_TSPAN_ROLE_UNSPECIFIED, SP_TSPAN_ROLE_PARAGRAPH, SP_TSPAN_ROLE_LINE };

class SPTSpan final : public SPItem {
public:
    SPTSpan();
    ~SPTSpan() override;
    int tag() const override { return tag_of<decltype(*this)>; }

    unsigned int role : 2;
    TextTagAttributes attributes;

    void build(SPDocument* doc, Linea::XML::Node* repr) override;
    void release() override;
    void set(SPAttr key, const char* value) override;
    void update(SPCtx* ctx, unsigned int flags) override;
    void modified(unsigned int flags) override;
    Linea::XML::Node* write(Linea::XML::Document* doc, Linea::XML::Node* repr, unsigned int flags) override;

    Geom::OptRect bbox(const Geom::Affine& transform, SPItem::BBoxType type) const override;
    Linea::Util::NullableString typeName() const override;
    Linea::Util::NullableString displayName() const override;
};

#endif /* !LINEA_SP_TSPAN_H */
