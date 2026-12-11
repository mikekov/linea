// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Routines for dealing with lines (intersections, etc.)
 *
 * Authors:
 *   Maximilian Albert <Anhalter42@gmx.de>
 *
 * Copyright (C) 2007 authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef SEEN_LINE_GEOMETRY_H
#define SEEN_LINE_GEOMETRY_H

#include <optional>
#include <2geom/point.h>

#include "axis-manip.h" // FIXME: This is only for Box3D::epsilon; move that to a better location
#include "object/persp3d.h"

class SPDesktop;
typedef unsigned int guint32;

namespace Box3D {

class Line {
public:
    Line(const Geom::Point& start, const Geom::Point& vec, bool is_endpoint = true);
    Line(const Line& line);
    virtual ~Line() = default;
    Line& operator = (const Line& line);
    virtual std::optional<Geom::Point> intersect(const Line& line);
    inline Geom::Point direction() { return v_dir; }

    Geom::Point closest_to(const Geom::Point& pt); // returns the point on the line closest to pt

    friend inline std::ostream& operator << (std::ostream& out_file, const Line& in_line);
    std::optional<Geom::Point> intersection_with_viewbox(SPDesktop* desktop);
    inline bool lie_on_same_side(const Geom::Point& A, const Geom::Point& B) {
        /* If A is a point in the plane and n is the normal vector of the line then
           the sign of dot(A, n) specifies the half-plane in which A lies.
           Thus A and B lie on the same side if the dot products have equal sign. */
        return ((Geom::dot(A, normal) - d0) * (Geom::dot(B, normal) - d0)) > 0;
    }

    double lambda(const Geom::Point pt);
    inline Geom::Point point_from_lambda(const double lambda) { return (pt + lambda * Geom::unit_vector(v_dir)); }

protected:
    void set_direction(const Geom::Point& dir);
    inline static bool pts_coincide(const Geom::Point pt1, const Geom::Point pt2) {
        return (Geom::L2(pt2 - pt1) < epsilon);
    }

    Geom::Point pt;
    Geom::Point v_dir;
    Geom::Point normal;
    Geom::Coord d0;
};

inline double determinant(const Geom::Point& a, const Geom::Point& b) {
    return (a[Geom::X] * b[Geom::Y] - a[Geom::Y] * b[Geom::X]);
}
std::pair<double, double> coordinates(const Geom::Point& v1, const Geom::Point& v2, const Geom::Point& w);
bool lies_in_sector(const Geom::Point& v1, const Geom::Point& v2, const Geom::Point& w);
bool lies_in_quadrangle(const Geom::Point& A, const Geom::Point& B, const Geom::Point& C, const Geom::Point& D,
                        const Geom::Point& pt);
std::pair<Geom::Point, Geom::Point> side_of_intersection(const Geom::Point& A, const Geom::Point& B,
                                                         const Geom::Point& C, const Geom::Point& D,
                                                         const Geom::Point& pt, const Geom::Point& dir);

/** A function to print out the Line.  It just prints out the coordinates of start point and
    direction on the given output stream */
inline std::ostream& operator << (std::ostream& out_file, const Line& in_line) {
    out_file << "Start: " << in_line.pt << "  Direction: " << in_line.v_dir;
    return out_file;
}

} // namespace Box3D

#endif /* !SEEN_LINE_GEOMETRY_H */
