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

#ifndef INKSCAPE_DISPLAY_DRAWING_TEXT_H
#define INKSCAPE_DISPLAY_DRAWING_TEXT_H

#include <memory>

#include "display/drawing-group.h"
#include "display/nr-style.h"
#include "util/cached_map.h"

struct FillStrokePaints;
class SPStyle;
class FontInstance;

namespace Inkscape {

class Pixbuf;

class DrawingGlyphs : public DrawingItem {
public:
    DrawingGlyphs(Drawing& drawing);
    int tag() const override { return tag_of<decltype(*this)>; }

    void setGlyph(std::shared_ptr<FontInstance> font, unsigned int glyph, const Geom::Affine& trans);
    void setStyle(const SPStyle* style, const SPStyle* context_style = nullptr) override; // Not to be used
    Geom::IntRect getPickBox() const { return bbox_pick_scaled; };

protected:
    ~DrawingGlyphs() override = default;

    unsigned _updateItem(const Geom::IntRect& area, const UpdateContext& ctx, unsigned flags, unsigned reset) override;
    DrawingItem* _pickItem(const Geom::Point& p, double delta, const Geom::OptIntRect& area_world,
                           unsigned flags) override;

    std::shared_ptr<Pixbuf> _get_svg_glyph(const std::shared_ptr<FontInstance>& font, unsigned int glyph_id) const;

    std::shared_ptr<const void> _font_data; // keeps alive pathvec, pathvec_ref, and pixbuf
    unsigned int _glyph;
    float _width; // These three are used to set up bounding box
    float _asc;   //
    float _dsc;   //
    float _pl;    // phase length

    double design_units;
    cairo_font_face_t* cairo_font_face = nullptr; // Cairo font face for color glyphs.
    bool has_svg = false;
    bool has_png = false;
    bool has_layers = false;                   // COLRv0
    bool has_paint = false;                    // COLRv1 HB 7.0.0
    const Geom::PathVector* pathvec = nullptr; // pathvector of glyph.
    const Inkscape::Pixbuf* pixbuf = nullptr;  // pixbuf, if SVG font
    Geom::Rect bbox_exact;                     // Exact bounding box of glyph.
    Geom::Rect bbox_pick;                      // Pick bounding box of glyph.
    Geom::Rect bbox_draw;                      // Draw bounding box of glyph (adds space for text decorations)
    // Geom::IntRect        bbox_exact_scaled;
    Geom::IntRect bbox_pick_scaled;
    Geom::IntRect bbox_draw_scaled;

    char* font_descr; // For debugging

    friend class DrawingText;
};

class DrawingText : public DrawingGroup {
public:
    DrawingText(Drawing& drawing);
    int tag() const override { return tag_of<decltype(*this)>; }

    bool addComponent(const std::shared_ptr<FontInstance>& font, int unsigned glyph, const Geom::Affine& trans,
                      float width, float ascent, float descent, float phase_length);
    void setStyle(const SPStyle* style, const SPStyle* context_style = nullptr) override;

private:
    void _setContextPaints(const FillStrokePaints& context_paints) override;

protected:
    ~DrawingText() override = default;

    unsigned _updateItem(const Geom::IntRect& area, const UpdateContext& ctx, unsigned flags, unsigned reset) override;
    unsigned _renderItem(DrawingContext& dc, RenderContext& rc, const Geom::IntRect& area, unsigned flags,
                         const DrawingItem* stop_at) const override;
    void _clipItem(DrawingContext& dc, RenderContext& rc, const Geom::IntRect& area) const override;
    DrawingItem* _pickItem(const Geom::Point& p, double delta, const Geom::OptIntRect& area_world,
                           unsigned flags) override;
    bool _canClip() const override { return true; }

    void decorateItem(DrawingContext& dc, double phase_length, bool under) const;
    void decorateStyle(DrawingContext& dc, double vextent, double xphase, const Geom::Point& p1, const Geom::Point& p2,
                       double thickness) const;
    NRStyle _nrstyle;

    bool style_vector_effect_stroke : 1;
    bool style_stroke_extensions_hairline : 1;
    SPWindRule style_clip_rule;

    friend class DrawingGlyphs;
};

} // namespace Inkscape

#endif // INKSCAPE_DISPLAY_DRAWING_TEXT_H
