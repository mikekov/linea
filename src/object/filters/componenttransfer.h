// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * @brief SVG component transferfilter effect
 *//*
 * Authors:
 *   Hugo Rodrigues <haa.rodrigues@gmail.com>
 *
 * Copyright (C) 2006 Hugo Rodrigues
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */
#ifndef SP_FECOMPONENTTRANSFER_H_SEEN
#define SP_FECOMPONENTTRANSFER_H_SEEN

#include "sp-filter-primitive.h"

namespace Linea {
namespace Filters {
class FilterComponentTransfer;
} // namespace Filters
} // namespace Linea

class SPFeComponentTransfer final : public SPFilterPrimitive {
public:
    int tag() const override { return tag_of<decltype(*this)>; }

protected:
    void build(SPDocument* doc, Linea::XML::Node* repr) override;
    void release() override;
    void modified(unsigned flags) override;

    void child_added(Linea::XML::Node* child, Linea::XML::Node* ref) override;
    void remove_child(Linea::XML::Node* child) override;

    std::unique_ptr<Linea::Filters::FilterPrimitive> build_renderer(Linea::DrawingItem* item) const override;
};

#endif // SP_FECOMPONENTTRANSFER_H_SEEN
