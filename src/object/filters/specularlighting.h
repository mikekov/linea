// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * @brief SVG specular lighting filter effect
 *//*
 * Authors:
 *   Hugo Rodrigues <haa.rodrigues@gmail.com>
 *   Jean-Rene Reinhard <jr@komite.net>
 *
 * Copyright (C) 2006 Hugo Rodrigues
 *               2007 authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef SP_FESPECULARLIGHTING_H_SEEN
#define SP_FESPECULARLIGHTING_H_SEEN

#include <cstdint>
#include <optional>

#include "number-opt-number.h"
#include "sp-filter-primitive.h"

namespace Linea {
namespace Filters {
class FilterSpecularLighting;
} // namespace Filters
} // namespace Linea

class SPFeSpecularLighting final : public SPFilterPrimitive {
public:
    int tag() const override { return tag_of<decltype(*this)>; }

private:
    float surfaceScale = 1.0f;
    float specularConstant = 1.0f;
    float specularExponent = 1.0f;

    std::optional<Linea::Colors::Color> lighting_color;

    bool surfaceScale_set = false;
    bool specularConstant_set = false;
    bool specularExponent_set = false;

    NumberOptNumber kernelUnitLength; // TODO

protected:
    void build(SPDocument* doc, Linea::XML::Node* repr) override;
    void set(SPAttr key, const char* value) override;
    void modified(unsigned flags) override;
    Linea::XML::Node* write(Linea::XML::Document* doc, Linea::XML::Node* repr, unsigned flags) override;

    void child_added(Linea::XML::Node* child, Linea::XML::Node* ref) override;
    void remove_child(Linea::XML::Node* child) override;
    void order_changed(Linea::XML::Node* child, Linea::XML::Node* old_repr,
                       Linea::XML::Node* new_repr) override;

    std::unique_ptr<Linea::Filters::FilterPrimitive> build_renderer(Linea::DrawingItem* item) const override;
};

#endif // SP_FESPECULARLIGHTING_H_SEEN
