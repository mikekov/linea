// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef SEEN_CANVAS_ITEM_GROUP_H
#define SEEN_CANVAS_ITEM_GROUP_H

/**
 * A CanvasItem that contains other CanvasItems.
 */
/*
 * Author:
 *   Tavmjong Bah
 *
 * Copyright (C) 2020 Tavmjong Bah
 *
 * Rewrite of SPCanvasGroup
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "canvas-item.h"

namespace Linea {

class CanvasItemGroup final : public CanvasItem {
public:
    CanvasItemGroup(CanvasItemGroup* group);
    CanvasItemGroup(CanvasItemContext* context);

    // Geometry
    void visit_page_rects(const std::function<void(const Geom::Rect&)>&) const override;

    // Selection
    CanvasItem* pick_item(const Geom::Point& p);

protected:
    friend class CanvasItem;        // access to items
    friend class CanvasItemContext; // access to destructor

    ~CanvasItemGroup() override;

    void _update(bool propagate) override;
    void _mark_net_invisible() override;
    void _render(Linea::CanvasItemBuffer& buf) const override;
    void _invalidate_ctrl_handles() override;

    /**
     * Type for linked list storing CanvasItems.
     * Used to speed deletion when a group contains a large number of items (as in nodes for a complex path).
     */
    using CanvasItemList =
        boost::intrusive::list<Linea::CanvasItem,
                               boost::intrusive::member_hook<Linea::CanvasItem, boost::intrusive::list_member_hook<>,
                                                             &Linea::CanvasItem::member_hook>>;

    CanvasItemList items;
};

} // namespace Linea

#endif // SEEN_CANVAS_ITEM_H
