// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * @brief SVG offset filter effect
 *//*
 * Authors:
 *   Hugo Rodrigues <haa.rodrigues@gmail.com>
 *
 * Copyright (C) 2006 Hugo Rodrigues
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef SP_FEOFFSET_H_SEEN
#define SP_FEOFFSET_H_SEEN

#include "sp-filter-primitive.h"

class SPFeOffset final : public SPFilterPrimitive {
public:
    int tag() const override { return tag_of<decltype(*this)>; }

    Geom::Rect calculate_region(const Geom::Rect& region) const override;
    Geom::Point get_offset() const { return {dx, dy}; }

private:
    double dx = 0.0;
    double dy = 0.0;

    void build(SPDocument* doc, Inkscape::XML::Node* repr) override;
    void set(SPAttr key, const char* value) override;

    std::unique_ptr<Inkscape::Filters::FilterPrimitive> build_renderer(Inkscape::DrawingItem* item) const override;
};

#endif // SP_FEOFFSET_H_SEEN
