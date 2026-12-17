// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * SVG drawing for display.
 *//*
 * Authors:
 *   Krzysztof Kosiński <tweenk.pl@gmail.com>
 *   Johan Engelen <j.b.c.engelen@alumnus.utwente.nl>
 *
 * Copyright (C) 2011-2012 Authors
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "drawing.h"

#include <array>

#include "cairo-utils.h"
#include "drawing-context.h"
#include "nr-filter-gaussian.h"
#include "nr-filter-types.h"
#include "threading.h"

namespace Inkscape {

// Hardcoded grayscale color matrix values as default.
static auto constexpr grayscale_matrix = std::array{0.21, 0.72, 0.072, 0.0, 0.0, 0.21, 0.72, 0.072, 0.0, 0.0,
                                                    0.21, 0.72, 0.072, 0.0, 0.0, 0.0,  0.0,  0.0,   1.0, 0.0};

static unsigned render_flags(RenderMode mode, RenderModifier modifiers) {
    // Modifiers only apply to the normal render pass; they are ignored in outline mode.
    if (mode == RenderMode::OUTLINE) {
        return DrawingItem::RENDER_OUTLINE;
    }
    unsigned flags = DrawingItem::RENDER_DEFAULT;
    if (modifiers & RenderModifier::NO_FILTERS) {
        flags |= DrawingItem::RENDER_NO_FILTERS;
    }
    if (modifiers & RenderModifier::VISIBLE_HAIRLINES) {
        flags |= DrawingItem::RENDER_VISIBLE_HAIRLINES;
    }
    return flags;
}

Drawing::Drawing()
    : _grayscale_matrix(std::vector<double>(grayscale_matrix.begin(), grayscale_matrix.end()))
    , _outline_color(Colors::Color::black())
    , _clip_outline_color(Colors::Color::black())
    , _mask_outline_color(Colors::Color::black())
    , _image_outline_color(Colors::Color::black()) {}

Drawing::~Drawing() {
    delete _root;
    drain_obsolete();
}

void Drawing::setRoot(DrawingItem* root) {
    delete _root;
    _root = root;
    if (_root) {
        assert(_root->_child_type == DrawingItem::ChildType::ORPHAN);
        _root->_child_type = DrawingItem::ChildType::ROOT;
    }
}

void Drawing::setRenderMode(RenderMode mode) {
    defer([=, this] {
        if (mode == _rendermode) return;
        _root->_markForRendering();
        _rendermode = mode;
        _renderOptionsChanged();
    });
}

void Drawing::setRenderModifiers(RenderModifier modifiers) {
    defer([=, this] {
        if (modifiers == _rendermodifiers) return;
        _root->_markForRendering();
        _rendermodifiers = modifiers;
        _renderOptionsChanged();
    });
}

void Drawing::_renderOptionsChanged() {
    _root->_markForUpdate(DrawingItem::STATE_ALL, true);
    _clearCache();
}

void Drawing::setColorMode(ColorMode mode) {
    defer([=, this] {
        if (mode == _colormode) return;
        _colormode = mode;
        if (_rendermode != RenderMode::OUTLINE || _image_outline_mode) {
            _root->_markForRendering();
        }
    });
}

void Drawing::setOutlineOverlay(bool outlineoverlay) {
    defer([=, this] {
        if (outlineoverlay == _outlineoverlay) return;
        _outlineoverlay = outlineoverlay;
        _root->_markForUpdate(DrawingItem::STATE_ALL, true);
    });
}

void Drawing::setGrayscaleMatrix(double value_matrix[20]) {
    defer([=, this] {
        _grayscale_matrix =
            Filters::FilterColorMatrix::ColorMatrixMatrix(std::vector<double>(value_matrix, value_matrix + 20));
        if (_rendermode != RenderMode::OUTLINE) {
            _root->_markForRendering();
        }
    });
}

void Drawing::setOutlineColor(Colors::Color col) {
    defer([=, this] {
        _outline_color = std::move(col);
        if (_rendermode == RenderMode::OUTLINE || _outlineoverlay) {
            _root->_markForRendering();
        }
    });
}

void Drawing::setClipOutlineColor(Colors::Color col) {
    defer([=, this] {
        _clip_outline_color = std::move(col);
        if (_rendermode == RenderMode::OUTLINE || _outlineoverlay) {
            _root->_markForRendering();
        }
    });
}

void Drawing::setMaskOutlineColor(Colors::Color col) {
    defer([=, this] {
        _mask_outline_color = std::move(col);
        if (_rendermode == RenderMode::OUTLINE || _outlineoverlay) {
            _root->_markForRendering();
        }
    });
}

void Drawing::setImageOutlineColor(Colors::Color col) {
    defer([=, this] {
        _image_outline_color = std::move(col);
        if ((_rendermode == RenderMode::OUTLINE || _outlineoverlay) && !_image_outline_mode) {
            _root->_markForRendering();
        }
    });
}

void Drawing::setImageOutlineMode(bool enabled) {
    defer([=, this] {
        _image_outline_mode = enabled;
        if (_rendermode == RenderMode::OUTLINE || _outlineoverlay) {
            _root->_markForRendering();
        }
    });
}

void Drawing::setFilterQuality(int quality) {
    defer([=, this] {
        _filter_quality = quality;
        if (_rendermode != RenderMode::OUTLINE && !(_rendermodifiers & RenderModifier::NO_FILTERS)) {
            _root->_markForUpdate(DrawingItem::STATE_ALL, true);
            _clearCache();
        }
    });
}

void Drawing::setBlurQuality(int quality) {
    defer([=, this] {
        _blur_quality = quality;
        if (_rendermode != RenderMode::OUTLINE && !(_rendermodifiers & RenderModifier::NO_FILTERS)) {
            _root->_markForUpdate(DrawingItem::STATE_ALL, true);
            _clearCache();
        }
    });
}

void Drawing::setDithering(bool use_dithering) {
    defer([=, this] {
        _use_dithering = use_dithering;
#if CAIRO_VERSION >= CAIRO_VERSION_ENCODE(1, 18, 0)
        if (_rendermode != RenderMode::OUTLINE) {
            _root->_markForUpdate(DrawingItem::STATE_ALL, true);
            _clearCache();
        }
#endif
    });
}

void Drawing::setCacheBudget(size_t bytes) {
    defer([=, this] {
        _cache_budget = bytes;
        _pickItemsForCaching();
    });
}

void Drawing::setCacheLimit(const Geom::OptIntRect& rect) {
    defer([=, this] {
        _cache_limit = rect;
        if (rect && _canvas_scale != 1.0) {
            _cache_limit = (Geom::Rect(*rect) * Geom::Scale(_canvas_scale)).roundOutwards();
        }
        for (auto item : _cached_items) {
            item->_markForUpdate(DrawingItem::STATE_CACHE, false);
        }
    });
}

void Drawing::setClip(std::optional<Geom::PathVector>&& clip) {
    defer([=, this] {
        if (clip == _clip) return;
        _clip = std::move(clip);
        _root->_markForRendering();
    });
}

void Drawing::setAntialiasingOverride(std::optional<Antialiasing> antialiasing_override) {
    defer([=, this] {
        _antialiasing_override = antialiasing_override;
        _root->_markForUpdate(DrawingItem::STATE_ALL, true);
        _clearCache();
    });
}

void Drawing::setNumDispatchThreads(int num) {
    set_num_dispatch_threads(num);
}

void Drawing::update(const Geom::IntRect& area, const Geom::Affine& affine, unsigned flags, unsigned reset) {
    if (_root) {
        _root->update(area, {affine}, flags, reset);
    }
    if (flags & DrawingItem::STATE_CACHE) {
        // Process the updated cache scores.
        _pickItemsForCaching();
    }
}

void Drawing::render(DrawingContext& dc, const Geom::IntRect& area, unsigned flags) const {
    apply_antialias(dc, _antialiasing_override.value_or(Antialiasing(_root->_antialias)));

    auto rc = RenderContext{.outline_color = _outline_color,
                            .antialiasing_override = _antialiasing_override,
                            .dithering = _use_dithering};
    flags |= render_flags(_rendermode, _rendermodifiers);

    if (_clip) {
        dc.save();
        dc.path(*_clip * _root->_ctm);
        dc.clip();
    }
    _root->render(dc, rc, area, flags);
    if (_clip) {
        dc.restore();
    }
}

DrawingItem* Drawing::pick(const Geom::Point& p, double delta, const Geom::OptIntRect& area_world, unsigned flags) {
    Geom::OptIntRect scaled_area;
    if (area_world) {
        scaled_area = (Geom::Rect(*area_world) * Geom::Scale(_canvas_scale)).roundOutwards();
    }
    return _root->pick(p * Geom::Scale(_canvas_scale), delta * _canvas_scale, scaled_area, flags);
}

void Drawing::_pickItemsForCaching() {
    // Build sorted list of items that should be cached.
    std::vector<DrawingItem*> to_cache;
    size_t used = 0;
    for (auto& rec : _candidate_items) {
        if (used + rec.cache_size > _cache_budget) break;
        to_cache.emplace_back(rec.item);
        used += rec.cache_size;
    }
    std::reverse(to_cache.begin(), to_cache.end());

    // Uncache the items that are cached but should not be cached.
    // Note: setCached() modifies _cached_items, so the temporary container is necessary.
    std::vector<DrawingItem*> to_uncache;
    std::set_difference(_cached_items.begin(), _cached_items.end(), to_cache.begin(), to_cache.end(),
                        std::back_inserter(to_uncache));
    for (auto item : to_uncache) {
        item->_setCached(false);
    }

    // Cache all items that should be cached (no-op if already cached).
    for (auto item : to_cache) {
        item->_setCached(true);
    }
}

void Drawing::_clearCache() {
    // Note: setCached() modifies _cached_items, so the temporary container is necessary.
    std::vector<DrawingItem*> to_uncache;
    std::copy(_cached_items.begin(), _cached_items.end(), std::back_inserter(to_uncache));
    for (auto item : to_uncache) {
        item->_setCached(false, true);
    }
}

/*
 * Return average color over area. Used by Calligraphic, Dropper, and Spray tools.
 */
Colors::Color Drawing::averageColor(const Geom::IntRect& area) const {
    const auto scaled = (Geom::Rect(area) * Geom::Scale(_canvas_scale)).roundOutwards();
    auto surface = Cairo::ImageSurface::create(Cairo::Surface::Format::ARGB32, scaled.width(), scaled.height());
    auto dc = Inkscape::DrawingContext(surface->cobj(), scaled.min());
    render(dc, scaled);
    return ink_cairo_surface_average_color(surface->cobj());
}

/*
 * Return the average color inside the given path.
 */
Colors::Color Drawing::averageColor(const Geom::PathVector& path, bool evenodd) const {
    auto area = path.boundsExact();
    if (!area || area->hasZeroArea()) {
        return Colors::Color::transparent(); // Transparent black sRGB
    }

    // Scale the graphic so there's a predictable number of pixels to choose from
    static constexpr auto width = 200.0;
    static constexpr auto height = 200.0;

    auto affine = Geom::Scale(width / area->width(), height / area->height());
    auto offset = area->min() * affine;

    // Build a mask of pixels to ignore
    auto mask = Cairo::ImageSurface::create(Cairo::Surface::Format::A8, width, height);
    auto dc_mask = Inkscape::DrawingContext(mask->cobj(), offset);
    dc_mask.scale(affine);

    dc_mask.setFillRule(evenodd ? CAIRO_FILL_RULE_EVEN_ODD : CAIRO_FILL_RULE_WINDING);
    dc_mask.path(path);
    dc_mask.clip();
    dc_mask.setSource(1, 1, 1, 1);
    dc_mask.setOperator(CAIRO_OPERATOR_SOURCE);
    dc_mask.paint();

    // Render the output, no need to clip as the mask will say what values to use
    auto image = Cairo::ImageSurface::create(Cairo::Surface::Format::ARGB32, width, height);
    auto dc = Inkscape::DrawingContext(image->cobj(), offset);
    dc.scale(affine);
    render(dc, area->roundOutwards());

    return ink_cairo_surface_average_color(image->cobj(), mask->cobj());
}

/*
 * Convenience function to set high quality options for export.
 */
void Drawing::setExact() {
    setFilterQuality(Filters::FILTER_QUALITY_BEST);
    setBlurQuality(BLUR_QUALITY_BEST);
}

/*
 * Set the opacity of the drawing root drawing-item
 */
void Drawing::setOpacityOverride(std::optional<double> opacity) {
    _root->setOpacityOverride(opacity);
}

} // namespace Inkscape
