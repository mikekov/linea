// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * SVG <image> implementation
 *//*
 * Authors:
 *   Lauris Kaplinski <lauris@kaplinski.com>
 *   Edward Flick (EAF)
 *
 * Copyright (C) 1999-2005 Authors
 * Copyright (C) 2000-2001 Ximian, Inc.
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef SEEN_LINEA_SP_IMAGE_H
#define SEEN_LINEA_SP_IMAGE_H

#include <memory>
#include <glibmm/ustring.h>
#include <2geom/pathvector.h>

#include "sp-dimensions.h"
#include "sp-item.h"
#include "viewbox.h"

#define SP_IMAGE_HREF_MODIFIED_FLAG SP_OBJECT_USER_MODIFIED_FLAG_A

namespace Linea {
class Pixbuf;
class URI;
} // namespace Linea
class SPImage final
    : public SPItem
    , public SPViewBox
    , public SPDimensions {
public:
    SPImage();
    ~SPImage() override;
    int tag() const override { return tag_of<decltype(*this)>; }

    Geom::Rect clipbox;
    double sx, sy;
    double ox, oy;
    double dpi;
    double prev_width, prev_height;

    std::optional<Geom::PathVector> curve; // This curve is at the image's boundary for snapping

    char* href;
    char* color_profile;

    std::shared_ptr<const Linea::Pixbuf> pixbuf;
    bool missing = true;

    void build(SPDocument* document, Linea::XML::Node* repr) override;
    void release() override;
    void set(SPAttr key, const char* value) override;
    void update(SPCtx* ctx, unsigned int flags) override;
    Linea::XML::Node* write(Linea::XML::Document* xml_doc, Linea::XML::Node* repr,
                               unsigned int flags) override;
    void modified(unsigned int flags) override;

    Geom::OptRect bbox(const Geom::Affine& transform, SPItem::BBoxType type) const override;
    void print(SPPrintContext* ctx) override;
    Linea::Util::NullableString typeName() const override;
    Linea::Util::NullableString displayName() const override;
    char* description() const override;
    Linea::DrawingItem* show(Linea::Drawing& drawing, unsigned int key, unsigned int flags) override;
    void snappoints(std::vector<Linea::SnapCandidatePoint>& p,
                    const Linea::SnapPreferences* snapprefs) const override;
    ItemTransformPlan planTransformEmbedding(const Geom::Affine& transform, const TransformOptions& options) override;
    Geom::Affine applyTransformPlan(const ItemTransformPlan& plan) override;
    void previewTransformView(Linea::DrawingItem& view, const ItemTransformPlan& plan,
                              const Geom::Affine& absorbed) const override;
    void clearTransformPreviewView(Linea::DrawingItem& view) const override;

    void apply_profile(Linea::Pixbuf* pixbuf);

    const Geom::PathVector* get_curve() const;
    void refresh_if_outdated();
    bool cropToArea(Geom::Rect area);
    bool cropToArea(const Geom::IntRect& area);

    Linea::URI getURI() const;

private:
    static Linea::Pixbuf* readImage(const gchar* href, const gchar* absref, const gchar* base, double svgdpi = 0);
    static Linea::Pixbuf* getBrokenImage(double width, double height);
};

/* Return duplicate of curve or NULL */
void sp_embed_image(Linea::XML::Node* imgnode, Linea::Pixbuf* pb);
void sp_embed_svg(Linea::XML::Node* image_node, const std::string& fn);

#endif
