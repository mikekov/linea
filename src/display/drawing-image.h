// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * Bitmap image belonging to an SVG drawing.
 *//*
 * Authors:
 *   Krzysztof Kosiński <tweenk.pl@gmail.com>
 *
 * Copyright (C) 2011 Authors
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef INKSCAPE_DISPLAY_DRAWING_IMAGE_H
#define INKSCAPE_DISPLAY_DRAWING_IMAGE_H

#include <memory>
#include <cairo.h>
#include <2geom/transforms.h>

#include "display/drawing-item.h"

namespace Inkscape {
class Pixbuf;

class DrawingImage : public DrawingItem {
public:
    DrawingImage(Drawing& drawing);
    int tag() const override { return tag_of<decltype(*this)>; }

    void setStyle(const SPStyle* style, const SPStyle* context_style = nullptr) override;

    void setPixbuf(std::shared_ptr<const Inkscape::Pixbuf> pb);
    void setScale(double sx, double sy);
    void setOrigin(const Geom::Point& o);
    void setClipbox(const Geom::Rect& box);
    void setExtend(cairo_extend_t extend);
    Geom::Rect bounds() const;

protected:
    ~DrawingImage() override = default;

    unsigned _updateItem(const Geom::IntRect& area, const UpdateContext& ctx, unsigned flags, unsigned reset) override;
    unsigned _renderItem(DrawingContext& dc, RenderContext& rc, const Geom::IntRect& area, unsigned flags,
                         const DrawingItem* stop_at) const override;
    DrawingItem* _pickItem(const Geom::Point& p, double delta, const Geom::OptIntRect& area_world,
                           unsigned flags) override;

    std::shared_ptr<const Inkscape::Pixbuf> _pixbuf;

    SPImageRendering style_image_rendering;

    // TODO: the following three should probably be merged into a new Geom::Viewbox object
    Geom::Rect _clipbox; ///< for preserveAspectRatio
    Geom::Point _origin;
    Geom::Scale _scale;
    cairo_extend_t _extend;
};

} // namespace Inkscape

#endif // INKSCAPE_DISPLAY_DRAWING_IMAGE_H
