// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * @brief SVG Gaussian blur filter effect
 *//*
 * Authors:
 *   Hugo Rodrigues <haa.rodrigues@gmail.com>
 *
 * Copyright (C) 2006 Hugo Rodrigues
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef SP_GAUSSIANBLUR_H_SEEN
#define SP_GAUSSIANBLUR_H_SEEN

#include "number-opt-number.h"
#include "sp-filter-primitive.h"

class SPGaussianBlur final : public SPFilterPrimitive {
public:
    int tag() const override { return tag_of<decltype(*this)>; }

    Geom::Rect calculate_region(const Geom::Rect& region) const override;

    const NumberOptNumber& get_std_deviation() const { return stdDeviation; }
    void set_deviation(const NumberOptNumber& stdDeviation);

private:
    NumberOptNumber stdDeviation;

protected:
    void build(SPDocument* document, Inkscape::XML::Node* repr) override;
    void set(SPAttr key, const char* value) override;

    std::unique_ptr<Inkscape::Filters::FilterPrimitive> build_renderer(Inkscape::DrawingItem* item) const override;
};

#endif // SP_GAUSSIANBLUR_H_SEEN
