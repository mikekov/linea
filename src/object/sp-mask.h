// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef SEEN_SP_MASK_H
#define SEEN_SP_MASK_H

/*
 * SVG <mask> implementation
 *
 * Authors:
 *   Lauris Kaplinski <lauris@kaplinski.com>
 *   Abhishek Sharma
 *
 * Copyright (C) 2003 authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include <memory>
#include <vector>
#include <2geom/rect.h>

#include "object-view.h"
#include "sp-object-group.h"
#include "uri-references.h"
#include "xml/node.h"

namespace Linea {
class Drawing;
class DrawingItem;
class DrawingGroup;
} // namespace Linea

class SPMask final : public SPObjectGroup {
public:
    SPMask();
    ~SPMask() override;
    int tag() const override { return tag_of<decltype(*this)>; }

    bool mask_content_units() const { return maskContentUnits; }

    // Fixme: Hack used by cairo-renderer.
    Geom::OptRect get_last_bbox() const { return views.back().bbox; }

    static const char* create(std::vector<Linea::XML::Node*>& reprs, SPDocument* document);

    Linea::DrawingItem* show(Linea::Drawing& drawing, unsigned key, const Geom::OptRect& bbox);
    void hide(unsigned key);
    void setBBox(unsigned key, const Geom::OptRect& bbox);

    Geom::OptRect geometricBounds(const Geom::Affine& transform) const;
    Geom::OptRect visualBounds(const Geom::Affine& transform) const;

protected:
    void build(SPDocument* doc, Linea::XML::Node* repr) override;
    void release() override;
    void set(SPAttr key, const char* value) override;
    void update(SPCtx* ctx, unsigned flags) override;
    void modified(unsigned flags) override;
    Linea::XML::Node* write(Linea::XML::Document* doc, Linea::XML::Node* repr, unsigned flags) override;

    void child_added(Linea::XML::Node* child, Linea::XML::Node* ref) override;

private:
    bool maskUnits_set : 1;
    bool maskUnits : 1;

    bool maskContentUnits_set : 1;
    bool maskContentUnits : 1;

    using View = ObjectView<Linea::DrawingGroup>;
    std::vector<View> views;
    void update_view(View& v);
};

class SPMaskReference : public Linea::URIReference {
public:
    SPMaskReference(SPObject* obj)
        : URIReference(obj) {}

    SPMask* getObject() const { return static_cast<SPMask*>(URIReference::getObject()); }

    sigc::connection modified_connection;

protected:
    /**
     * If the owner element of this reference (the element with <... mask="...">)
     * is a child of the mask it refers to, return false.
     * \return false if obj is not a mask or if obj is a parent of this
     *         reference's owner element. True otherwise.
     */
    bool _acceptObject(SPObject* obj) const override;
};

#endif // SEEN_SP_MASK_H
