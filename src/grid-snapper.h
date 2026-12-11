// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * Grid Snapper for Rectangular and Axonometric Grids
 *//*
 * Authors: see git history
 *
 * Copyright (C) 2022 Authors
 * Copyright (C) Johan Engelen 2006-2007 <johan@shouraizou.nl>
 * Copyright (C) Lauris Kaplinski 2000
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */
#ifndef SEEN_GRID_SNAPPER_H_
#define SEEN_GRID_SNAPPER_H_

#include "line-snapper.h"

class SPGrid;

namespace Inkscape {

/**
 * Snapper class for grids
 */
class GridSnapper : public LineSnapper {
public:
    GridSnapper(const SPGrid* grid, SnapManager* sm, const Geom::Coord d);
    bool ThisSnapperMightSnap() const override;

    Geom::Coord getSnapperTolerance() const override; // returns the tolerance of the snapper in screen pixels (i.e.
                                                      // independent of zoom)
    bool getSnapperAlwaysSnap(const SnapSourceType& source) const override; // if true, then the snapper will always
                                                                            // snap, regardless of its tolerance

protected:
    LineList _getSnapLines(const Geom::Point& p) const override;
    SnappedLine& _addSnappedLine(IntermSnapResults& isr, const Geom::Point& snapped_point,
                                 const Geom::Coord& snapped_distance, const SnapSourceType& source, long source_num,
                                 const Geom::Point& normal_to_line, const Geom::Point& point_on_line) const override;
    void _addSnappedPoint(IntermSnapResults& isr, const Geom::Point& snapped_point, const Geom::Coord& snapped_distance,
                          const SnapSourceType& source, long source_num, bool constrained_snap) const override;
    void _addSnappedLinePerpendicularly(IntermSnapResults& isr, const Geom::Point& snapped_point,
                                        const Geom::Coord& snapped_distance, const SnapSourceType& source,
                                        long source_num, bool constrained_snap) const override;

private:
    const SPGrid* _grid;

    LineList getSnapLinesAxonom(const Geom::Point& p) const;
    LineList getSnapLinesPerspective(const Geom::Point& p) const;

    LineList get_snap_lines(const Geom::Point& p, int limit) const;
};

} // namespace Inkscape

#endif // SEEN_GRID_SNAPPER_H_
