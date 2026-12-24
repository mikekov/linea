// SPDX-License-Identifier: GPL-2.0-or-later
/** \file
 * @brief SVG morphology filter effect
 *//*
 * Authors:
 *   Hugo Rodrigues <haa.rodrigues@gmail.com>
 *
 * Copyright (C) 2006 Hugo Rodrigues
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef SP_FEMORPHOLOGY_H_SEEN
#define SP_FEMORPHOLOGY_H_SEEN

#include "display/nr-filter-morphology.h"
#include "number-opt-number.h"
#include "sp-filter-primitive.h"

class SPFeMorphology final : public SPFilterPrimitive {
public:
    int tag() const override { return tag_of<decltype(*this)>; }
    Geom::Rect calculate_region(const Geom::Rect& region) const override;
    Linea::Filters::FilterMorphologyOperator get_operator() const { return Operator; }
    const NumberOptNumber& get_radius() const { return radius; }

private:
    Linea::Filters::FilterMorphologyOperator Operator = Linea::Filters::MORPHOLOGY_OPERATOR_ERODE;
    NumberOptNumber radius = NumberOptNumber(0);

protected:
    void build(SPDocument* doc, Linea::XML::Node* repr) override;
    void set(SPAttr key, const char* value) override;

    std::unique_ptr<Linea::Filters::FilterPrimitive> build_renderer(Linea::DrawingItem* item) const override;
};

#endif // SP_FEMORPHOLOGY_H_SEEN
