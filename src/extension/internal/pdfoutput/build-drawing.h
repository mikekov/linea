// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Build PDF drawing elements
 *
 * Authors:
 *   Martin Owens <doctormo@geek-2.com?
 *
 * Copyright (C) 2024 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef EXTENSION_INTERNAL_PDFOUTPUT_BUILD_DRAWING_H
#define EXTENSION_INTERNAL_PDFOUTPUT_BUILD_DRAWING_H

#include "build-document.h"

class SPGroup;
class SPImage;
class SPShape;
class SPText;
class SPUse;

namespace Inkscape::Text {
class Layout;
}

namespace Inkscape::Extension::Internal::PdfBuilder {

class DrawContext {
public:
    DrawContext(Document& doc, capypdf::DrawContext ctx, bool soft_mask)
        : _ctx{std::move(ctx)}
        , _doc{doc}
        , _soft_mask{soft_mask} {}
    ~DrawContext() = default;

    void paint_item(const SPItem* item, const Geom::Affine& tr = Geom::identity(),
                    const SPStyle* context_style = nullptr);
    void paint_item_group(const SPGroup* group, const SPStyle* context_style);
    void paint_item_clone(const SPUse* use, const SPStyle* context_style);

    void paint_group(CapyPDF_TransparencyGroupId child_id, const SPStyle* style = nullptr,
                     const Geom::Affine& tr = Geom::identity(),
                     std::optional<CapyPDF_TransparencyGroupId> soft_mask = {});
    void paint_shape(const SPShape* shape, const SPStyle* context_style);
    void paint_raster(const SPImage* image);
    void paint_item_to_raster(const SPItem* item, const Geom::Affine& tr, double resolution, bool antialias);
    void paint_text_layout(const Text::Layout& layout, const SPStyle* context_style);
    void clip_text_layout(const Text::Layout& layout);

    void start_ocg(CapyPDF_OptionalContentGroupId ocgid);
    void end_ocg();

    bool set_shape(const SPShape* shape);
    bool set_shape_pathvector(const Geom::PathVector& pathv);
    void set_clip_path(std::optional<Geom::PathVector> clip, SPStyle* style = nullptr);
    void set_clip_rectangle(const Geom::OptRect& rect);

    void set_paint_style(const StyleMap& map, const SPStyle* style, const SPStyle* context_style);

    Document& get_document() { return _doc; }
    std::optional<double> get_softmask(double opacity) const;

protected:
    friend class Document;

    void set_matrix(const Geom::Affine& affine);
    void transform(const Geom::Affine& affine);
    bool should_rasterize(const SPObject& object, bool recursive = false);

    capypdf::DrawContext _ctx;
    Document& _doc;

private:
    void set_shape_path(const Geom::Path& path);
    bool set_shape_rectangle(const Geom::Rect& rect);

    bool _soft_mask = false;
};

class GroupContext : public DrawContext {
public:
    GroupContext(Document& doc, const Geom::OptRect& clip, bool soft_mask = false);

private:
};

class ItemContext : public GroupContext {
public:
    ItemContext(Document& doc, const SPItem* item);

    bool is_valid() const;
    ItemCacheKey cache_key() const;
    void paint();

private:
    const SPItem* _item;
};

} // namespace Inkscape::Extension::Internal::PdfBuilder

#endif /* !EXTENSION_INTERNAL_PDF_CAPYPDF_H */
