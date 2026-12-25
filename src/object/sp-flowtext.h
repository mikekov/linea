// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * TODO: insert short description here
 *//*
 * Authors: see git history
 *
 * Copyright (C) 2018 Authors
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */
#ifndef SEEN_SP_ITEM_FLOWTEXT_H
#define SEEN_SP_ITEM_FLOWTEXT_H

/*
 */

#include <memory>
#include <2geom/forward.h>

#include "desktop.h"
#include "libnrtype/Layout-TNG.h"
#include "libnrtype/style-attachments.h"
#include "sp-item.h"

namespace Linea {

class DrawingGroup;

} // namespace Linea

class SPFlowtext final : public SPItem {
public:
    SPFlowtext();
    ~SPFlowtext() override;
    int tag() const override { return tag_of<decltype(*this)>; }

    /** Completely recalculates the layout. */
    void rebuildLayout();

    /** Converts the flowroot in into a \<text\> tree, keeping all the formatting and positioning,
    but losing the automatic wrapping ability. */
    Linea::XML::Node* getAsText();

    // TODO check if these should return SPRect instead of SPItem

    SPItem* get_frame(const SPItem* after);

    const SPItem* get_frame(const SPItem* after) const;

    std::optional<Geom::Point> getBaselinePoint() const;

    bool has_internal_frame() const;

    // semiprivate:  (need to be accessed by the C-style functions still)
    Linea::Text::Layout layout;
    std::unordered_map<unsigned, Linea::Text::StyleAttachments> view_style_attachments;

    /** discards the drawing objects representing this text. */
    void _clearFlow(Linea::DrawingGroup* in_arena);

    double par_indent;

    bool _optimizeScaledText;

    /** Converts the text object to its component curves */
    Geom::PathVector getNormalizedBpath() const;

    /** Optimize scaled flow text on next set_transform. */
    void optimizeScaledText() { _optimizeScaledText = true; }

private:
    /** Recursively walks the xml tree adding tags and their contents. */
    void _buildLayoutInput(SPObject* root, std::unique_ptr<Shape> exclusion_shape,
                           SPObject** pending_line_break_object);

    /** calculates the union of all the \<flowregionexclude\> children
    of this flowroot. */
    std::unique_ptr<Shape> _buildExclusionShape() const;

public:
    void build(SPDocument* doc, Linea::XML::Node* repr) override;
    void release() override;

    void child_added(Linea::XML::Node* child, Linea::XML::Node* ref) override;
    void remove_child(Linea::XML::Node* child) override;

    void set(SPAttr key, const char* value) override;
    ItemTransformPlan planTransformEmbedding(const Geom::Affine& transform, const TransformOptions& options) override;
    Geom::Affine applyTransformPlan(const ItemTransformPlan& plan) override;

    void update(SPCtx* ctx, unsigned int flags) override;
    void modified(unsigned int flags) override;
    void fix_overflow_flowregion(bool inverse);

    Linea::XML::Node* write(Linea::XML::Document* doc, Linea::XML::Node* repr, unsigned int flags) override;

    Geom::OptRect bbox(const Geom::Affine& transform, SPItem::BBoxType type) const override;
    void print(SPPrintContext* ctx) override;
    Linea::Util::NullableString typeName() const override;
    Linea::Util::NullableString displayName() const override;
    char* description() const override;
    Linea::DrawingItem* show(Linea::Drawing& drawing, unsigned int key, unsigned int flags) override;
    void hide(unsigned int key) override;
    void snappoints(std::vector<Linea::SnapCandidatePoint>& p,
                    const Linea::SnapPreferences* snapprefs) const override;
};

SPItem* create_flowtext_with_internal_frame(SPGroup* parent, SPCSSAttr* css, Geom::Rect rect_doc);

#endif // SEEN_SP_ITEM_FLOWTEXT_H
