// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef SEEN_GUIDE_SNAPPER_H
#define SEEN_GUIDE_SNAPPER_H
/*
 * Authors:
 *   Lauris Kaplinski <lauris@kaplinski.com>
 *   Frank Felfe <innerspace@iname.com>
 *   Carl Hetherington <inkscape@carlh.net>
 *
 * Copyright (C) 1999-2002 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "line-snapper.h"

class SPNamedView;

namespace Inkscape {

/**
 * Snap to guides.
 */
class GuideSnapper : public LineSnapper {
public:
    GuideSnapper(SnapManager* sm, const Geom::Coord d);
    bool ThisSnapperMightSnap() const override;

    Geom::Coord getSnapperTolerance() const override; // returns the tolerance of the snapper in screen pixels (i.e.
                                                      // independent of zoom)
    bool getSnapperAlwaysSnap(const SnapSourceType& source) const override; // if true, then the snapper will always
                                                                            // snap, regardless of its tolerance

private:
    LineList _getSnapLines(const Geom::Point& p) const override;
    SnappedLine& _addSnappedLine(IntermSnapResults& isr, const Geom::Point& snapped_point,
                                 const Geom::Coord& snapped_distance, const SnapSourceType& source, long source_num,
                                 const Geom::Point& normal_to_line, const Geom::Point& point_on_line) const override;
    void _addSnappedLinesOrigin(IntermSnapResults& isr, const Geom::Point& origin, const Geom::Coord& snapped_distance,
                                const SnapSourceType& source, long source_num, bool constrained_snap) const override;
    void _addSnappedLinePerpendicularly(IntermSnapResults& isr, const Geom::Point& snapped_point,
                                        const Geom::Coord& snapped_distance, const SnapSourceType& source,
                                        long source_num, bool constrained_snap) const override;
    void _addSnappedPoint(IntermSnapResults& isr, const Geom::Point& snapped_point, const Geom::Coord& snapped_distance,
                          const SnapSourceType& source, long source_num, bool constrained_snap) const override;
};

} // namespace Inkscape

#endif
