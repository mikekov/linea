// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef INKSCAPE_HELPER_GEOM_H
#define INKSCAPE_HELPER_GEOM_H

/**
 * @file
 * Specific geometry functions for Inkscape, not provided my lib2geom.
 */
/*
 * Author:
 *   Johan Engelen <goejendaagh@zonnet.nl>
 *
 * Copyright (C) 2008 Johan Engelen
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include <vector>
#include <2geom/affine.h>
#include <2geom/forward.h>
#include <2geom/rect.h>

#include "livarot/LivarotDefs.h"
#include "mathfns.h"

Geom::OptRect bounds_fast_transformed(const Geom::PathVector& pv, const Geom::Affine& t);
Geom::OptRect bounds_exact_transformed(const Geom::PathVector& pv, const Geom::Affine& t);

void pathv_matrix_point_bbox_wind_distance(const Geom::PathVector& pathv, const Geom::Affine& m, const Geom::Point& pt,
                                           Geom::Rect* bbox, int* wind, Geom::Coord* dist, Geom::Coord tolerance,
                                           const Geom::Rect* viewbox);

bool pathvs_have_nonempty_overlap(const Geom::PathVector& a, const Geom::PathVector& b);
bool pathv_fully_contains(const Geom::PathVector& a, const Geom::PathVector& b, FillRule fill_rule,
                          double precision = Geom::EPSILON);

// Functions used mostly by LPE's
size_t count_pathvector_nodes(const Geom::PathVector& pathv);
size_t count_path_nodes(const Geom::Path& path);
size_t count_pathvector_curves(const Geom::PathVector& pathv);
size_t count_path_curves(const Geom::Path& path);

bool pointInTriangle(const Geom::Point& p, const Geom::Point& p1, const Geom::Point& p2, const Geom::Point& p3);
Geom::PathVector pathv_to_linear_and_cubic_beziers(const Geom::PathVector& pathv);
Geom::PathVector pathv_to_linear(const Geom::PathVector& pathv, double maxdisp);
Geom::PathVector pathv_to_cubicbezier(const Geom::PathVector& pathv, bool nolines);
bool pathv_similar(const Geom::PathVector& apv, const Geom::PathVector& bpv, double precission = 0.001);
Geom::OptRect check_simple_rect(const Geom::PathVector& pathv, double precision = Geom::EPSILON);
void recursive_bezier4(const double x1, const double y1, const double x2, const double y2, const double x3,
                       const double y3, const double x4, const double y4, std::vector<Geom::Point>& pointlist,
                       int level);
bool approx_dihedral(const Geom::Affine& affine, double eps = 0.0001);

/// Returns signed area of triangle given by points; may be negative.
inline Geom::Coord triangle_area(const Geom::Point& p1, const Geom::Point& p2, const Geom::Point& p3) {
    using Geom::X;
    using Geom::Y;
    return p1[X] * p2[Y] + p1[Y] * p3[X] + p2[X] * p3[Y] - p2[Y] * p3[X] - p1[Y] * p2[X] - p1[X] * p3[Y];
}

inline auto round_down(const Geom::IntPoint& a, const Geom::IntPoint& b) {
    using namespace Inkscape::Util;
    return Geom::IntPoint(round_down(a.x(), b.x()), round_down(a.y(), b.y()));
}

inline auto expandedBy(Geom::IntRect rect, int amount) {
    rect.expandBy(amount);
    return rect;
}

inline auto expandedBy(Geom::Rect rect, double amount) {
    rect.expandBy(amount);
    return rect;
}

inline Geom::OptRect expandedBy(const Geom::OptRect& rect, double amount) {
    if (!rect) {
        return {};
    } else {
        return expandedBy(*rect, amount);
    }
}

inline auto operator / (double a, const Geom::Point& b) {
    return Geom::Point(a / b.x(), a / b.y());
}

inline auto absolute(const Geom::Point& a) {
    return Geom::Point(std::abs(a.x()), std::abs(a.y()));
}

inline auto min(const Geom::IntPoint& a) {
    return std::min(a.x(), a.y());
}

inline auto min(const Geom::Point& a) {
    return std::min(a.x(), a.y());
}

inline auto max(const Geom::IntPoint& a) {
    return std::max(a.x(), a.y());
}

inline auto max(const Geom::Point& a) {
    return std::max(a.x(), a.y());
}

/// Get the bounding box of a collection of points.
template <typename... Args>
auto bounds_of(const Geom::Point& pt, const Args&... args) {
    if constexpr (sizeof...(args) == 0) {
        return Geom::Rect(pt, pt);
    } else {
        auto rect = bounds_of(args...);
        rect.expandTo(pt);
        return rect;
    }
}

inline auto floor(const Geom::Rect& rect) {
    return Geom::Rect(rect.min().floor(), rect.max().floor());
}

inline auto roundedOutwards(const Geom::OptRect& rect) {
    return rect ? rect->roundOutwards() : Geom::OptIntRect();
}

/**
 * Compute the maximum factor by which @a affine can increase a vector's length.
 */
inline double max_expansion(const Geom::Affine& affine) {
    const auto t = (Geom::sqr(affine[0]) + Geom::sqr(affine[1]) + Geom::sqr(affine[2]) + Geom::sqr(affine[3])) / 2;
    const auto d = std::abs(affine.det());
    return std::sqrt(t + std::sqrt(std::max(t - d, 0.0) * (t + d)));
}

#endif // INKSCAPE_HELPER_GEOM_H
