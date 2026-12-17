// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * SVG drawing for display.
 *//*
 * Authors:
 *   Krzysztof Kosiński <tweenk.pl@gmail.com>
 *
 * Copyright (C) 2011 Authors
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef INKSCAPE_DISPLAY_DRAWING_H
#define INKSCAPE_DISPLAY_DRAWING_H

#include <optional>
#include <set>
#include <boost/operators.hpp>
#include <sigc++/sigc++.h>
#include <sigc++/signal.h>
#include <2geom/pathvector.h>
#include <2geom/rect.h>

#include "colors/color.h"
#include "display/drawing-item.h"
#include "display/rendermode.h"
#include "nr-filter-colormatrix.h"
#include "util/snapshot-context.h"

namespace Inkscape {

class DrawingItem;
class DrawingContext;

class Drawing : public Util::SnapshotContext<DrawingItem> {
public:
    Drawing();
    Drawing(const Drawing&) = delete;
    Drawing& operator = (const Drawing&) = delete;
    ~Drawing();

    void setRoot(DrawingItem* root);
    DrawingItem* root() { return _root; }

    void setRenderMode(RenderMode);
    void setRenderModifiers(RenderModifier);
    void setColorMode(ColorMode);
    void setOutlineOverlay(bool);
    void setGrayscaleMatrix(double[20]);
    void setOutlineColor(Colors::Color);
    void setClipOutlineColor(Colors::Color);
    void setMaskOutlineColor(Colors::Color);
    void setImageOutlineColor(Colors::Color);
    void setImageOutlineMode(bool);
    void setFilterQuality(int);
    void setBlurQuality(int);
    void setDithering(bool);
    void setCanvasScale(double scale) { _canvas_scale = scale; }
    void setSelectZeroOpacity(bool select_zero_opacity) { _select_zero_opacity = select_zero_opacity; }
    void setCacheBudget(size_t bytes);
    void setCacheLimit(const Geom::OptIntRect& rect);
    void setClip(std::optional<Geom::PathVector>&& clip);
    void setAntialiasingOverride(std::optional<Antialiasing> antialiasing_override);
    void setNumDispatchThreads(int num);

    RenderMode renderMode() const { return _rendermode; }
    RenderModifier renderModifiers() const { return _rendermodifiers; }
    ColorMode colorMode() const { return _colormode; }
    bool outlineOverlay() const { return _outlineoverlay; }
    auto& grayscaleMatrix() const { return _grayscale_matrix; }
    const Colors::Color& outlineColor() const { return _outline_color; }
    const Colors::Color& clipOutlineColor() const { return _clip_outline_color; }
    const Colors::Color& maskOutlineColor() const { return _mask_outline_color; }
    const Colors::Color& imageOutlineColor() const { return _image_outline_color; }
    bool imageOutlineMode() const { return _image_outline_mode; }
    int filterQuality() const { return _filter_quality; }
    int blurQuality() const { return _blur_quality; }
    bool useDithering() const { return _use_dithering; }
    double canvasScale() const { return _canvas_scale; }
    bool selectZeroOpacity() const { return _select_zero_opacity; }
    const Geom::OptIntRect& cacheLimit() const { return _cache_limit; }

    void update(const Geom::IntRect& area = Geom::IntRect::infinite(), const Geom::Affine& affine = Geom::identity(),
                unsigned flags = DrawingItem::STATE_ALL, unsigned reset = 0);
    void render(DrawingContext& dc, const Geom::IntRect& area, unsigned flags = 0) const;
    DrawingItem* pick(const Geom::Point& p, double delta, const Geom::OptIntRect& area_world, unsigned flags);

    // Convenience
    Colors::Color averageColor(const Geom::IntRect& area) const;
    Colors::Color averageColor(const Geom::PathVector& path, bool evenodd) const;
    void setExact();
    void setOpacityOverride(std::optional<double> opacity = {});

    sigc::connection connectDrawingUpdated(const sigc::slot<void()>& slot) {
        return _drawing_updated_signal.connect(slot);
    }
    sigc::connection connectRedrewArea(const sigc::slot<void(Geom::IntRect)>& slot) {
        return _redraw_area_signal.connect(slot);
    }
    sigc::connection connectItemDeleted(const sigc::slot<void(unsigned)>& slot) {
        return _item_deleted_signal.connect(slot);
    }

private:
    void _pickItemsForCaching();
    void _clearCache();
    void _renderOptionsChanged();

    DrawingItem* _root = nullptr;

    RenderMode _rendermode = RenderMode::NORMAL;
    RenderModifier _rendermodifiers = RenderModifier::NONE;
    ColorMode _colormode = ColorMode::NORMAL;
    bool _outlineoverlay = false;
    Filters::FilterColorMatrix::ColorMatrixMatrix _grayscale_matrix;
    Colors::Color _outline_color;
    Colors::Color _clip_outline_color;
    Colors::Color _mask_outline_color;
    Colors::Color _image_outline_color;
    bool _image_outline_mode = false; ///< Always draw images as images, even in outline mode.
    int _filter_quality = 0;
    int _blur_quality = 0;
    bool _use_dithering = true;
    double _canvas_scale = 1.0; ///< Scale from canvas coordinates to drawing coordinates (pixel preview).
    size_t _cache_budget = 0;   ///< Maximum allowed size of cache.
    Geom::OptIntRect _cache_limit;
    std::optional<Geom::PathVector> _clip;
    bool _select_zero_opacity = false;
    std::optional<Antialiasing> _antialiasing_override;

    std::set<DrawingItem*> _cached_items; // modified by DrawingItem::_setCached()
    CacheSet _candidate_items;            // keep this list always sorted with std::greater

    sigc::signal<void()> _drawing_updated_signal;
    sigc::signal<void(Geom::IntRect)> _redraw_area_signal;
    sigc::signal<void(unsigned)> _item_deleted_signal;

    friend class DrawingItem;
};

} // namespace Inkscape

#endif // INKSCAPE_DISPLAY_DRAWING_H
