// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Author:
 *   Tavmjong Bah
 *
 * Copyright (C) 2020 Tavmjong Bah
 *
 * Rewrite of GridCanvasItem.
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */
#ifndef SEEN_CANVAS_ITEM_GRID_H
#define SEEN_CANVAS_ITEM_GRID_H

#include <cstdint>
#include <2geom/point.h>
#include <2geom/rect.h>

#include "canvas-item.h"
#include "helper/perspective-grid.h"
#include "preferences.h"

namespace Inkscape {

class CanvasItemGrid : public CanvasItem {
public:
    CanvasItemGrid(CanvasItemGroup* group);

    // Selection
    bool contains(const Geom::Point& p, double tolerance = 0) override;

    // Properties
    void set_major_color(uint32_t color);
    void set_minor_color(uint32_t color);
    void set_origin(const Geom::Point& point);
    void set_spacing(const Geom::Point& point);
    void set_dotted(bool b);
    void set_major_line_interval(int n);
    void set_no_emp_when_zoomed_out(bool noemp);

    // Clip grid rendering to a page boundary (document coordinates). Pass an empty
    // rect to disable clipping and let the grid cover the whole canvas again.
    void set_page_rect(const Geom::OptRect& rect);

protected:
    ~CanvasItemGrid() override = default;

    // Intersects the current clip region with the page boundary (if one has been set),
    // in screen coordinates. Must be called after buf.cr has been translated to screen
    // space and before any grid drawing, while buf.cr is in a saved state so the caller
    // can undo the clip with a matching restore().
    void _clip_to_page(const Inkscape::CanvasItemBuffer& buf) const;

    bool _dotted;

    Geom::Point _origin;

    Geom::Point _spacing; /**< Spacing between elements of the grid */

    int _major_line_interval;
    bool _no_emp_when_zoomed_out;
    uint32_t _major_color;
    uint32_t _minor_color;

    Geom::OptRect _page_rect; /**< Optional page boundary (document coordinates) to clip rendering to. */

private:
    std::unique_ptr<Preferences::PreferencesObserver> _pref_tracker;
};

/** Canvas Item for rectangular grids */
class CanvasItemGridXY final : public CanvasItemGrid {
public:
    CanvasItemGridXY(CanvasItemGroup* group);

protected:
    friend class GridSnapperXY;

    void _update(bool propagate) override;
    void _render(CanvasItemBuffer& buf) const override;

    bool scaled[2];    /**< Whether the grid is in scaled mode, which can
                            be different in the X or Y direction, hence two
                            variables */
    Geom::Point ow;    /**< Transformed origin by the affine for the zoom */
    Geom::Point sw[2]; /**< Transformed spacing by the affine for the zoom */
};

class CanvasItemGridTiles final : public CanvasItemGrid {
public:
    CanvasItemGridTiles(CanvasItemGroup* group);

    void set_gap_size(Geom::Point gap_size);
    void set_margin_size(Geom::Point margin_size);

protected:
    friend class GridSnapperXY;

    void _update(bool propagate) override;
    void _render(CanvasItemBuffer& buf) const override;

    Geom::Point _world_origin;
    Geom::Point _world_pitch[2];
    Geom::Point _world_corners[4];
    Geom::Point _world_margin_corners[4];

    Geom::Point _gap;
    Geom::Point _margin;
};

/** Canvas Item for axonometric grids */
class CanvasItemGridAxonom final : public CanvasItemGrid {
public:
    CanvasItemGridAxonom(CanvasItemGroup* group);

    // Properties
    void set_angle_x(double value);
    void set_angle_z(double value);
    void set_angle_y_vertical(bool vertical);

protected:
    friend class GridSnapperAxonom;

    void _update(bool propagate) override;
    void _render(CanvasItemBuffer& buf) const override;

    // Helper function to update the derived Y angle
    void update_derived_angle_y();

    bool scaled;           /**< Whether the grid is in scaled mode */
    bool angle_y_vertical; /**< Whether the Y angle stays fixed at its default vertical value */

    double angle_deg[3];      /**< Angle of each axis (note that angle[Y] == 0) */
    double angle_rad[3];      /**< Angle of each axis (note that angle[Y] == 0) */
    Geom::Point direction[3]; /**<  direction of line in screen coordinates */
    Geom::Point normal[3];    /**< vector perpendicular to lines, also defines spacing, in screen coordinates */

    Geom::Point ow; /**< Transformed origin by the affine for the zoom and rotation */
};

class CanvasItemGridPerspective final : public CanvasItemGrid {
public:
    CanvasItemGridPerspective(CanvasItemGroup* group);
    void set_perspective(const PerspectiveGrid& perspective);

protected:
    void _update(bool propagate) override;
    void _render(CanvasItemBuffer& buf) const override;

private:
    PerspectiveGrid _perspective;
};

} // namespace Inkscape

#endif // SEEN_CANVAS_ITEM_GRID_H
