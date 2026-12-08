// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * TODO: insert short description here
 *//*
 * Authors: see git history
 *
 * Copyright (C) 2018 Authors
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */
#ifndef SP_MESH_GRADIENT_H
#define SP_MESH_GRADIENT_H

/** \file
 * SPMeshGradient: SVG <meshgradient> implementation.
 */

#include "sp-gradient.h"
#include "svg/svg-length.h"

/** Mesh gradient. */
class SPMeshGradient final : public SPGradient {
public:
    SPMeshGradient();
    ~SPMeshGradient() override;
    int tag() const override { return tag_of<decltype(*this)>; }

    SVGLength x; // Upper left corner of meshgradient
    SVGLength y; // Upper right corner of mesh
    SPMeshType type;
    bool type_set;

    PaintServerType getPaintType() const override { return PaintServerType::MESH_GRADIENT; }
    std::vector<std::vector<SPGradientPatch>> getGradientPatches() const override;

protected:
    void build(SPDocument* document, Inkscape::XML::Node* repr) override;
    void set(SPAttr key, const char* value) override;
    Inkscape::XML::Node* write(Inkscape::XML::Document* xml_doc, Inkscape::XML::Node* repr,
                               unsigned int flags) override;
};

#endif /* !SP_MESH_GRADIENT_H */
