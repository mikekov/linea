// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * Group belonging to an SVG drawing element.
 *//*
 * Authors:
 *   Krzysztof Kosiński <tweenk.pl@gmail.com>
 *
 * Copyright (C) 2011 Authors
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef INKSCAPE_DISPLAY_DRAWING_SHAPE_H
#define INKSCAPE_DISPLAY_DRAWING_SHAPE_H

#include "display/drawing-item.h"
#include "display/nr-style.h"

struct FillStrokePaints;
class SPStyle;

namespace Inkscape {

class DrawingShape : public DrawingItem {
public:
    DrawingShape(Drawing& drawing);
    int tag() const override { return tag_of<decltype(*this)>; }

    void setPath(std::shared_ptr<const Geom::PathVector> curve);
    void setStyle(const SPStyle* style, const SPStyle* context_style = nullptr) override;
    void setCurveTransform(std::optional<Geom::Affine> trans);
    void setStrokeScale(double scale);
    void setPaintDelta(const std::optional<Geom::Affine>& fill_delta,
                       const std::optional<Geom::Affine>& stroke_delta);

private:
    void _setContextPaints(const FillStrokePaints& context_paints) override;

protected:
    ~DrawingShape() override = default;

    unsigned _updateItem(const Geom::IntRect& area, const UpdateContext& ctx, unsigned flags, unsigned reset) override;
    unsigned _renderItem(DrawingContext& dc, RenderContext& rc, const Geom::IntRect& area, unsigned flags,
                         const DrawingItem* stop_at) const override;
    void _clipItem(DrawingContext& dc, RenderContext& rc, const Geom::IntRect& area) const override;
    DrawingItem* _pickItem(const Geom::Point& p, double delta, const Geom::OptIntRect& area_world,
                           unsigned flags) override;
    bool _canClip() const override { return true; }

    Geom::Affine curveTransform(const Geom::Affine& ctm) const {
        return _curve_transform ? *_curve_transform * ctm : ctm;
    }
    void _submitCurve(DrawingContext& dc) const;
    void _renderFill(DrawingContext& dc, RenderContext& rc, const Geom::IntRect& area) const;
    void _renderStroke(DrawingContext& dc, RenderContext& rc, const Geom::IntRect& area, unsigned flags) const;
    void _renderMarkers(DrawingContext& dc, RenderContext& rc, const Geom::IntRect& area, unsigned flags,
                        const DrawingItem* stop_at) const;

    bool style_vector_effect_stroke : 1;
    bool style_stroke_extensions_hairline : 1;
    SPWindRule style_clip_rule;
    SPWindRule style_fill_rule;
    unsigned style_opacity : 24;

    void _applyPaintDelta();

    std::shared_ptr<const Geom::PathVector> _curve;
    std::optional<Geom::Affine> _curve_transform; ///< Maps source curve coords to this item's coords
    double _stroke_scale = 1.0;
    std::optional<Geom::Affine> _paint_delta_fill;
    std::optional<Geom::Affine> _paint_delta_stroke;
    NRStyle _nrstyle;

    DrawingItem* _last_pick;
    unsigned _repick_after;
};

} // namespace Inkscape

#endif // INKSCAPE_DISPLAY_DRAWING_SHAPE_H
