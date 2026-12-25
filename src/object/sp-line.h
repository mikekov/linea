// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef SEEN_SP_LINE_H
#define SEEN_SP_LINE_H

/*
 * SVG <line> implementation
 *
 * Authors:
 *   Lauris Kaplinski <lauris@kaplinski.com>
 *   Abhishek Sharma
 *   Jon A. Cruz <jon@joncruz.org>
 *
 * Copyright (C) 1999-2002 Lauris Kaplinski
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "sp-shape.h"
#include "svg/svg-length.h"

class SPLine final : public SPShape {
public:
    SPLine();
    ~SPLine() override;
    int tag() const override { return tag_of<decltype(*this)>; }

    SVGLength x1;
    SVGLength y1;
    SVGLength x2;
    SVGLength y2;

    void build(SPDocument* document, Linea::XML::Node* repr) override;
    Linea::XML::Node* write(Linea::XML::Document* xml_doc, Linea::XML::Node* repr,
                               unsigned int flags) override;
    void set(SPAttr key, const char* value) override;

    Linea::Util::NullableString typeName() const override;
    Linea::Util::NullableString displayName() const override;
    ItemTransformPlan planTransformEmbedding(const Geom::Affine& transform, const TransformOptions& options) override;
    Geom::Affine applyTransformPlan(const ItemTransformPlan& plan) override;
    void convert_to_guides() const override;
    void update(SPCtx* ctx, unsigned int flags) override;

    void set_shape() override;
};

#endif // SEEN_SP_LINE_H
