// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * @brief SVG turbulence filter effect
 *//*
 * Authors:
 *   Felipe Corrêa da Silva Sanches <juca@members.fsf.org>
 *   Hugo Rodrigues <haa.rodrigues@gmail.com>
 *
 * Copyright (C) 2006 Hugo Rodrigues
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef SP_FETURBULENCE_H_SEEN
#define SP_FETURBULENCE_H_SEEN

#include "display/nr-filter-turbulence.h"
#include "number-opt-number.h"
#include "sp-filter-primitive.h"

class SPFeTurbulence final : public SPFilterPrimitive {
public:
    int tag() const override { return tag_of<decltype(*this)>; }

private:
    int numOctaves = 0;
    double seed = 0.0f;
    bool stitchTiles = false;
    Linea::Filters::FilterTurbulenceType type = Linea::Filters::TURBULENCE_FRACTALNOISE;
    bool updated = false;

    NumberOptNumber baseFrequency;
    SVGLength x, y, height, width;

protected:
    void build(SPDocument* doc, Linea::XML::Node* repr) override;
    void set(SPAttr key, const char* value) override;
    Linea::XML::Node* write(Linea::XML::Document* doc, Linea::XML::Node* repr, unsigned flags) override;

    std::unique_ptr<Linea::Filters::FilterPrimitive> build_renderer(Linea::DrawingItem* item) const override;
};

#endif // SP_FETURBULENCE_H_SEEN
