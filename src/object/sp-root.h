// SPDX-License-Identifier: GPL-2.0-or-later
/** \file
 * SPRoot: SVG \<svg\> implementation.
 */
/*
 * Authors:
 *   Lauris Kaplinski <lauris@kaplinski.com>
 *
 * Copyright (C) 1999-2002 Lauris Kaplinski
 * Copyright (C) 2000-2001 Ximian, Inc.
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef SP_ROOT_H_SEEN
#define SP_ROOT_H_SEEN

#include "display/drawing-item.h" // for DrawingItem
#include "sp-dimensions.h"        // for SPDimensions
#include "sp-item-group.h"        // for SPGroup
#include "util/cast.h"            // for tag_of
#include "version.h"              // for Version
#include "viewbox.h"              // for SPViewBox
#include "xml/node.h"             // for Node

class SPDefs;
class SPDocument;
enum class SPAttr;

/** \<svg\> element */
class SPRoot final
    : public SPGroup
    , public SPViewBox
    , public SPDimensions {
public:
    SPRoot();
    ~SPRoot() override;
    int tag() const override { return tag_of<decltype(*this)>; }

    char* onload;

    /**
     * Primary \<defs\> element where we put new defs (patterns, gradients etc.).
     *
     * At the time of writing, this is chosen as the first \<defs\> child of
     * this \<svg\> element: see writers of this member in sp-root.cpp.
     */
    SPDefs* defs;

    void build(SPDocument* document, Linea::XML::Node* repr) override;
    void release() override;
    void set(SPAttr key, const char* value) override;
    void update(SPCtx* ctx, unsigned int flags) override;
    Linea::XML::Node* write(Linea::XML::Document* xml_doc, Linea::XML::Node* repr,
                               unsigned int flags) override;

    void modified(unsigned int flags) override;
    void child_added(Linea::XML::Node* child, Linea::XML::Node* ref) override;
    void remove_child(Linea::XML::Node* child) override;

    Linea::DrawingItem* show(Linea::Drawing& drawing, unsigned int key, unsigned int flags) override;
    void print(SPPrintContext* ctx) override;
    Linea::Util::NullableString typeName() const override;
    Linea::Util::NullableString displayName() const override;

    void updateDocVersion();

    // Copy out the x/y coordinates for editing
    SVGLength root_x;
    SVGLength root_y;

    // Version information
    Linea::Version svg_version;
    Linea::Version inkscape_version;

private:
    void unset_x_and_y();
    void setRootDimensions();
};

#endif /* !SP_ROOT_H_SEEN */
