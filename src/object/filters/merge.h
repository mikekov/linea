// SPDX-License-Identifier: GPL-2.0-or-later
/** \file
 * SVG merge filter effect
 *//*
 * Authors:
 *   Hugo Rodrigues <haa.rodrigues@gmail.com>
 *
 * Copyright (C) 2006 Hugo Rodrigues
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */
#ifndef SP_FEMERGE_H_SEEN
#define SP_FEMERGE_H_SEEN

#include "sp-filter-primitive.h"

class SPFeMerge final : public SPFilterPrimitive {
public:
    int tag() const override { return tag_of<decltype(*this)>; }

protected:
    void modified(unsigned flags) override;

    void child_added(Linea::XML::Node* child, Linea::XML::Node* ref) override;
    void remove_child(Linea::XML::Node* child) override;
    void order_changed(Linea::XML::Node* child, Linea::XML::Node* old_ref, Linea::XML::Node* new_ref) override;

    void resolve_slots(SlotResolver&) override;
    std::unique_ptr<Linea::Filters::FilterPrimitive> build_renderer(Linea::DrawingItem* item) const override;
};

#endif // SP_FEMERGE_H_SEEN
