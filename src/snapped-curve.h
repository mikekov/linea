// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef SEEN_SNAPPEDCURVE_H
#define SEEN_SNAPPEDCURVE_H

/**
 *    \file src/snapped-curve.h
 *    \brief SnappedCurve class.
 *
 *    Authors:
 *      Diederik van Lierop <mail@diedenrezi.nl>
 *
 *    Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include <list>
#include <vector>
#include <2geom/forward.h>

#include "snapped-line.h"
#include "snapped-point.h"

namespace Inkscape {

/// Class describing the result of an attempt to snap to a curve.
class SnappedCurve : public SnappedPoint {
public:
    SnappedCurve();
    SnappedCurve(const Geom::Point& snapped_point, const Geom::Point& tangent, int num_path, int num_segm,
                 const Geom::Coord& snapped_distance, const Geom::Coord& snapped_tolerance, const bool& always_snap,
                 const bool& fully_constrained, const Geom::Curve* curve, SnapSourceType source, long source_num,
                 SnapTargetType target, Geom::OptRect target_bbox);
    ~SnappedCurve();
    Inkscape::SnappedPoint intersect(const SnappedCurve& curve, const Geom::Point& p,
                                     Geom::Affine dt2doc) const; // intersect with another SnappedCurve
    Inkscape::SnappedPoint intersect(const SnappedLine& line, const Geom::Point& p,
                                     Geom::Affine dt2doc) const; // intersect with a SnappedLine

private:
    const Geom::Curve* _curve;
    int _num_path; // Unique id of the path to which this segment belongs too
    int _num_segm; // Sequence number of this segment in the path
};

} // namespace Inkscape

bool getClosestCurve(const std::list<Inkscape::SnappedCurve>& list, Inkscape::SnappedCurve& result,
                     bool exclude_paths = false, bool paths_only = false);
bool getClosestIntersectionCS(const std::list<Inkscape::SnappedCurve>& list, const Geom::Point& p,
                              Inkscape::SnappedPoint& result, Geom::Affine dt2doc);
bool getClosestIntersectionCL(const std::list<Inkscape::SnappedCurve>& list1,
                              const std::list<Inkscape::SnappedLine>& list2, const Geom::Point& p,
                              Inkscape::SnappedPoint& result, Geom::Affine dt2doc);

#endif /* !SEEN_SNAPPEDCURVE_H */
