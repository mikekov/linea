// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef SEEN_SP_PATH_H
#define SEEN_SP_PATH_H

/*
 * SVG <path> implementation
 *
 * Authors:
 *   Lauris Kaplinski <lauris@kaplinski.com>
 *   Ximian, Inc.
 *   Johan Engelen
 *
 * Copyright (C) 1999-2002 Lauris Kaplinski
 * Copyright (C) 2000-2001 Ximian, Inc.
 * Copyright (C) 1999-2012 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "sp-conn-end-pair.h"
#include "sp-shape.h"
#include "style-internal.h" // For SPStyleSrc

/**
 * SVG <path> implementation
 */
class SPPath final : public SPShape {
public:
    SPPath();
    ~SPPath() override;
    int tag() const override { return tag_of<decltype(*this)>; }

    int nodesInPath() const;
    friend class SPConnEndPair;
    SPConnEndPair connEndPair;

    void build(SPDocument* document, Linea::XML::Node* repr) override;
    void release() override;
    void update(SPCtx* ctx, unsigned int flags) override;

    void set(SPAttr key, const char* value) override;
    void update_patheffect(bool write) override;
    Linea::XML::Node* write(Linea::XML::Document* xml_doc, Linea::XML::Node* repr,
                               unsigned int flags) override;

    Linea::Util::NullableString typeName() const override;
    Linea::Util::NullableString displayName() const override;
    char* description() const override;
    ItemTransformPlan planTransformEmbedding(const Geom::Affine& transform, const TransformOptions& options) override;
    Geom::Affine applyTransformPlan(const ItemTransformPlan& plan) override;
    void removeTransformsRecursively(const SPObject* root) override;
    void convert_to_guides() const override;

private:
    SPStyleSrc d_source; // Source of 'd' value, saved for output.
};

#endif // SEEN_SP_PATH_H
