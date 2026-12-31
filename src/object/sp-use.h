// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef SEEN_SP_USE_H
#define SEEN_SP_USE_H

/*
 * SVG <use> implementation
 *
 * Authors:
 *   Lauris Kaplinski <lauris@kaplinski.com>
 *   Jon A. Cruz <jon@joncruz.org>
 *
 * Copyright (C) 1999-2014 Authors
 * Copyright (C) 1999-2002 Lauris Kaplinski
 * Copyright (C) 2000-2001 Ximian, Inc.
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "sp-dimensions.h"
#include "sp-item.h"

class SPUseReference;

class SPUse final
    : public SPItem
    , public SPDimensions {
public:
    SPUse();
    ~SPUse() override;
    int tag() const override { return tag_of<decltype(*this)>; }

    // item built from the original's repr (the visible clone)
    // relative to the SPUse itself, it is treated as a child, similar to a grouped item relative to its group
    SPItem* child;

    // SVG attrs
    char* href;

    // the reference to the original object
    SPUseReference* ref;

    // a sigc connection for delete notifications
    sigc::connection _delete_connection;
    sigc::connection _changed_connection;

    // a sigc connection for transformed signal, used to do move compensation
    sigc::connection _transformed_connection;

    void build(SPDocument* doc, Linea::XML::Node* repr) override;
    void release() override;
    void set(SPAttr key, const char* value) override;
    Linea::XML::Node* write(Linea::XML::Document* xml_doc, Linea::XML::Node* repr,
                               unsigned int flags) override;
    void update(SPCtx* ctx, unsigned int flags) override;
    void modified(unsigned int flags) override;

    Geom::OptRect bbox(const Geom::Affine& transform, SPItem::BBoxType bboxtype) const override;
    std::optional<Geom::PathVector> documentExactBounds() const override;
    Linea::Util::NullableString typeName() const override;
    Linea::Util::NullableString displayName() const override;
    char* description() const override;
    void print(SPPrintContext* ctx) override;
    Linea::DrawingItem* show(Linea::Drawing& drawing, unsigned int key, unsigned int flags) override;
    void hide(unsigned int key) override;
    void snappoints(std::vector<Linea::SnapCandidatePoint>& p,
                    const Linea::SnapPreferences* snapprefs) const override;

    SPItem* root();
    const SPItem* root() const;
    int cloneDepth() const;

    SPItem* unlink();
    SPItem* get_original() const;
    SPItem* get_original(bool at_chain_end) const;
    Geom::Affine get_parent_transform() const;
    Geom::Affine get_root_transform() const;
    bool has_xy_offset() const;
    Geom::Translate get_xy_offset() const;
    SPItem* trueOriginal() const;
    bool anyInChain(bool (*predicate)(const SPItem*)) const;

    void getLinked(std::vector<SPObject*>& objects,
                   LinkedObjectNature direction = LinkedObjectNature::ANY) const override;

private:
    void href_changed();
    void move_compensate(const Geom::Affine* mp, SPItem* original, int mode);
    void delete_self();
};

#endif
