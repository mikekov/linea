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

#ifndef INKSCAPE_DISPLAY_DRAWING_GROUP_H
#define INKSCAPE_DISPLAY_DRAWING_GROUP_H

#include "display/drawing-item.h"

namespace Inkscape {

class DrawingGroup : public DrawingItem {
public:
    DrawingGroup(Drawing& drawing);
    int tag() const override { return tag_of<decltype(*this)>; }

    bool pickChildren() { return _pick_children; }
    void setPickChildren(bool);

    void setChildTransform(const Geom::Affine&);

protected:
    ~DrawingGroup() override = default;

    unsigned _updateItem(const Geom::IntRect& area, const UpdateContext& ctx, unsigned flags, unsigned reset) override;
    unsigned _renderItem(DrawingContext& dc, RenderContext& rc, const Geom::IntRect& area, unsigned flags,
                         const DrawingItem* stop_at) const override;
    void _clipItem(DrawingContext& dc, RenderContext& rc, const Geom::IntRect& area) const override;
    DrawingItem* _pickItem(const Geom::Point& p, double delta, const Geom::OptIntRect& area_world,
                           unsigned flags) override;
    bool _canClip() const override { return true; }

    std::unique_ptr<Geom::Affine> _child_transform;
};

} // namespace Inkscape

#endif // INKSCAPE_DISPLAY_DRAWING_GROUP_H
