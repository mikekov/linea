// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef INKSCAPE_UI_TOOLS_GRID_TOOL_H
#define INKSCAPE_UI_TOOLS_GRID_TOOL_H

/*
 * Grid tool: on-canvas editing of perspective grid vanishing points
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "ui/tools/tool-base.h"

class QTimer;
class SPGrid;
class SPKnot;
class SPObject;

namespace Inkscape::UI::Tools {

class GridTool : public ToolBase {
public:
    GridTool(SPDesktop* desktop);
    ~GridTool() override;

    bool root_handler(const CanvasEvent& event) override;

private:
    struct Dragger {
        SPKnot* knot = nullptr;
        SPGrid* grid = nullptr;
        int axis = 0;
    };

    void updateKnots();
    void queueRebuild();
    void watchGrids();
    void addDragger(SPGrid* grid, int axis);
    bool needsDragger(SPGrid* grid, int axis, const std::vector<SPObject*>& resources) const;
    void refreshPositions();
    Dragger* findDragger(SPKnot* knot);
    Dragger* findDragger(SPGrid* grid, int axis);
    bool isDragging() const;

    bool vpKnotRequest(SPKnot* knot, Geom::Point* point, guint state);
    void vpKnotMoved(SPKnot* knot, const Geom::Point& point, guint state);
    void vpKnotUngrabbed(SPKnot* knot, guint state);

    Geom::Point projectToHorizon(const Dragger& dragger, const Geom::Point& pos_dt) const;
    void writeDragger(const Dragger& dragger, const Geom::Point& pos_dt, bool move_horizon = false);

    std::vector<Dragger> _draggers;
    std::vector<SPObject*> _grids;
    std::vector<sigc::scoped_connection> _grid_connections;
    sigc::scoped_connection _doc_replaced_connection;
    QTimer* _rebuild_timer = nullptr;

    Modifiers::Modifier* mod_vp_confine;
    Modifiers::Modifier* mod_vp_move_horizon;
    Modifiers::Modifier* mod_move_no_snapping;
};

} // namespace Inkscape::UI::Tools

#endif // INKSCAPE_UI_TOOLS_GRID_TOOL_H
