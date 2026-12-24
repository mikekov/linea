// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef SEEN_SP_SYMBOL_H
#define SEEN_SP_SYMBOL_H

/*
 * SVG <symbol> implementation
 *
 * Authors:
 *   Lauris Kaplinski <lauris@kaplinski.com>
 *
 * Copyright (C) 1999-2003 Lauris Kaplinski
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

/*
 * This is quite similar in logic to <svg>
 * Maybe we should merge them somehow (Lauris)
 */

#include <2geom/affine.h>

#include "sp-dimensions.h"
#include "sp-item-group.h"
#include "viewbox.h"

class SPSymbol final
    : public SPGroup
    , public SPViewBox
    , public SPDimensions {
public:
    SPSymbol();
    ~SPSymbol() override;
    int tag() const override { return tag_of<decltype(*this)>; }

    void build(SPDocument* document, Linea::XML::Node* repr) override;
    void release() override;
    void set(SPAttr key, const char* value) override;
    void update(SPCtx* ctx, unsigned int flags) override;
    void unSymbol();
    Linea::XML::Node* write(Linea::XML::Document* xml_doc, Linea::XML::Node* repr,
                               unsigned int flags) override;

    void modified(unsigned int flags) override;
    void child_added(Linea::XML::Node* child, Linea::XML::Node* ref) override;

    std::optional<Geom::PathVector> documentExactBounds() const override;
    Linea::DrawingItem* show(Linea::Drawing& drawing, unsigned int key, unsigned int flags) override;
    void print(SPPrintContext* ctx) override;
    Geom::OptRect bbox(const Geom::Affine& transform, SPItem::BBoxType type) const override;
    void hide(unsigned int key) override;

public:
    // reference point
    SVGLength refX;
    SVGLength refY;
};

#endif
