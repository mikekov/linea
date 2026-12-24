// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * SVG <hatchPath> implementation
 */
/*
 * Author:
 *   Tomasz Boczkowski <penginsbacon@gmail.com>
 *   Jon A. Cruz <jon@joncruz.org>
 *
 * Copyright (C) 2014 Tomasz Boczkowski
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef SEEN_SP_HATCH_PATH_H
#define SEEN_SP_HATCH_PATH_H

#include <cstddef>
#include <optional>
#include <vector>
#include <glibmm/ustring.h>
#include <sigc++/connection.h>
#include <2geom/generic-interval.h>
#include <2geom/pathvector.h>

#include "display/drawing-item-ptr.h"
#include "object/sp-object.h"
#include "svg/svg-length.h"

namespace Linea {

class Drawing;
class DrawingShape;
class DrawingItem;

} // namespace Linea

class SPHatchPath final : public SPObject {
public:
    SPHatchPath();
    ~SPHatchPath() override;
    int tag() const override { return tag_of<decltype(*this)>; }

    SVGLength offset;

    bool isValid() const;

    Linea::DrawingItem* show(Linea::Drawing& drawing, unsigned int key, Geom::OptInterval extents);
    void hide(unsigned int key);

    void setStripExtents(unsigned int key, const Geom::OptInterval& extents);
    Geom::Interval bounds() const;

    Geom::PathVector calculateRenderCurve(unsigned key) const;

protected:
    void build(SPDocument* doc, Linea::XML::Node* repr) override;
    void release() override;
    void set(SPAttr key, const gchar* value) override;
    void update(SPCtx* ctx, unsigned int flags) override;

private:
    struct View {
        DrawingItemPtr<Linea::DrawingShape> drawingitem;
        Geom::OptInterval extents;
        unsigned key;
        View(DrawingItemPtr<Linea::DrawingShape> drawingitem, const Geom::OptInterval& extents, unsigned key);
    };
    std::vector<View> views;

    gdouble _repeatLength() const;
    void _updateView(View& view);
    Geom::PathVector _calculateRenderCurve(const View& view) const;

    void _readHatchPathVector(const char* str, Geom::PathVector& pathv, bool& continous_join);

    std::optional<Geom::PathVector> _curve;
    bool _continuous = false;
};

#endif // SEEN_SP_HATCH_PATH_H
