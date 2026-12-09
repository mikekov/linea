// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef SEEN_SNAPPEDLINE_H
#define SEEN_SNAPPEDLINE_H

/**
 *    \file src/snapped-line.h
 *    \brief SnappedLine class.
 *
 *    Authors:
 *      Diederik van Lierop <mail@diedenrezi.nl>
 *
 *    Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include <functional>
#include <list>
#include <vector>

#include "snapped-point.h"

namespace Inkscape {

/// Class describing the result of an attempt to snap to a line segment.
class SnappedLineSegment : public SnappedPoint {
public:
    SnappedLineSegment();
    SnappedLineSegment(const Geom::Point& snapped_point, const Geom::Coord& snapped_distance,
                       const SnapSourceType& source, long source_num, const SnapTargetType& target,
                       const Geom::Coord& snapped_tolerance, const bool& always_snap,
                       const Geom::Point& start_point_of_line, const Geom::Point& end_point_of_line);
    ~SnappedLineSegment();
    Inkscape::SnappedPoint intersect(const SnappedLineSegment& line) const; // intersect with another SnappedLineSegment
    Geom::LineSegment getLineSegment() const { return Geom::LineSegment(_start_point_of_line, _end_point_of_line); }

private:
    Geom::Point _start_point_of_line;
    Geom::Point _end_point_of_line;
};

/// Class describing the result of an attempt to snap to a line.
class SnappedLine : public SnappedPoint {
public:
    SnappedLine();
    SnappedLine(const Geom::Point& snapped_point, const Geom::Coord& snapped_distance, const SnapSourceType& source,
                long source_num, const SnapTargetType& target, const Geom::Coord& snapped_tolerance,
                const bool& always_snap, const Geom::Point& normal_to_line, const Geom::Point& point_on_line);
    ~SnappedLine();
    Inkscape::SnappedPoint intersect(const SnappedLine& line) const; // intersect with another SnappedLine
    // This line is described by this equation:
    //        a*x + b*y = c  <->  nx*px + ny+py = c  <->  n.p = c
    Geom::Point getNormal() const { return _normal_to_line; }                         // n = (nx, ny)
    Geom::Point getPointOnLine() const { return _point_on_line; }                     // p = (px, py)
    Geom::Coord getConstTerm() const { return dot(_normal_to_line, _point_on_line); } // c = n.p = nx*px + ny*py;
    Geom::Line getLine() const { return Geom::Line(_point_on_line, _point_on_line + Geom::rot90(_normal_to_line)); }
    std::function<bool(const Geom::Point&)> validity;

private:
    Geom::Point _normal_to_line;
    Geom::Point _point_on_line;
};

} // namespace Inkscape

bool getClosestSLS(const std::list<Inkscape::SnappedLineSegment>& list, Inkscape::SnappedLineSegment& result);
bool getClosestIntersectionSLS(const std::list<Inkscape::SnappedLineSegment>& list, Inkscape::SnappedPoint& result);
bool getClosestSL(const std::list<Inkscape::SnappedLine>& list, Inkscape::SnappedLine& result);
bool getClosestIntersectionSL(const std::list<Inkscape::SnappedLine>& list, Inkscape::SnappedPoint& result);
bool getClosestIntersectionSL(const std::list<Inkscape::SnappedLine>& list1,
                              const std::list<Inkscape::SnappedLine>& list2, Inkscape::SnappedPoint& result);

#endif /* !SEEN_SNAPPEDLINE_H */
