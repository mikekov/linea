#ifndef INKSCAPE_HELPER_PERSPECTIVE_GRID_H
#define INKSCAPE_HELPER_PERSPECTIVE_GRID_H

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>
#include <2geom/affine.h>
#include <2geom/line.h>
#include <2geom/rect.h>

namespace Inkscape {

struct PerspectiveGridLine {
    Geom::Point origin;
    Geom::Point direction;
    double cutoff = 0;
    bool major = false;
    bool horizon = false;

    bool accepts(const Geom::Point& point) const { return (point - origin).length() + 1e-7 >= cutoff; }

    std::vector<Geom::LineSegment> clip(const Geom::Rect& bounds) const {
        const auto segment = Geom::Line::from_origin_and_vector(origin, direction).clip(bounds);
        if (!segment) {
            return {};
        }
        auto first = Geom::dot(segment->initialPoint() - origin, direction);
        auto last = Geom::dot(segment->finalPoint() - origin, direction);
        if (first > last) {
            std::swap(first, last);
        }
        std::vector<Geom::LineSegment> result;
        const auto append = [&](double start, double end) {
            if (end > start) {
                result.emplace_back(origin + start * direction, origin + end * direction);
            }
        };
        if (cutoff == 0) {
            append(first, last);
        } else {
            append(first, std::min(last, -cutoff));
            append(std::max(first, cutoff), last);
        }
        return result;
    }
};

enum class PerspectiveGridParameter {
    VP1_X,
    VP1_Y,
    VP2_X,
    VP2_Y,
    VP3_X,
    VP3_Y,
    POINTS,
    HORIZON_ANGLE,
    ANGULAR_DIVISIONS
};

struct PerspectiveGridDefinition {
    // Number of vanishing points (1..3). Axes beyond it are drawn as parallel
    // line families instead — VPs at infinity. Persisted as "perspective-points".
    int points = 2;
    // Vanishing point coordinates in document px relative to the active page;
    // only the first `points` entries are used. Persisted as "perspective-vps",
    // six numbers clamped to ±1e9.
    std::array<Geom::Point, 3> vanishing_points = {Geom::Point(0, 400), Geom::Point(800, 400), Geom::Point(400, -400)};
    // Horizon direction in radians for one-point grids; with two or more
    // vanishing points the horizon is VP1→VP2 and this is unused. Persisted
    // as "perspective-angle" in degrees.
    double angle = 0;
    // Number of radial grid lines emanating from each vanishing point;
    // the fan is evenly spaced at 180°/angular_divisions. Persisted as
    // "perspective-density", clamped to 4..180 — see clamped_divisions().
    int angular_divisions = 30;
    // Cutoff distance in px around each vanishing point: radial grid lines are
    // suppressed inside it to hide the convergence tangle, and snapping ignores
    // it too. termination_radius() widens it so adjacent spokes stay ~4 px
    // apart at the cutoff. Not persisted — see SPGrid::setPerspective.
    double radius = 12;

    bool operator == (const PerspectiveGridDefinition&) const = default;

    PerspectiveGridDefinition transformed(const Geom::Affine& transform) const {
        auto result = *this;
        for (auto& point : result.vanishing_points) {
            point *= transform;
        }
        const auto direction = Geom::Point(std::cos(angle), std::sin(angle)) * transform.withoutTranslation();
        result.angle = std::atan2(direction.y(), direction.x());
        return result;
    }
};

struct PerspectiveGrid : PerspectiveGridDefinition {
    Geom::Point origin = Geom::Point(0, 0);
    double spacing = 40;

    bool operator == (const PerspectiveGrid&) const = default;

    Geom::Point horizon_direction() const {
        auto direction =
            points > 1 ? vanishing_points[1] - vanishing_points[0] : Geom::Point(std::cos(angle), std::sin(angle));
        return direction.length() > 1e-9 ? direction.normalized() : Geom::Point(1, 0);
    }

    int clamped_divisions() const { return std::clamp(angular_divisions, 4, 180); }

    double termination_radius() const { return std::max(radius, 4.0 / std::sin(M_PI / clamped_divisions())); }

    std::vector<PerspectiveGridLine> lines(const Geom::Rect& bounds, const Geom::Affine& transform, int major_interval,
                                           bool visible_only = true) const {
        std::vector<PerspectiveGridLine> result;
        if (transform.isSingular()) {
            return result;
        }
        const auto linear = transform.withoutTranslation();
        const auto horizon = horizon_direction();
        const auto count = clamped_divisions();
        const auto step = M_PI / count;
        const auto cutoff = visible_only ? termination_radius() : 0.0;
        major_interval = std::max(major_interval, 1);
        for (int axis = 0; axis < std::clamp(points, 1, 3); ++axis) {
            const auto vp = vanishing_points[axis] * transform;
            for (int index = 0; index < count; ++index) {
                const auto theta = std::atan2(horizon.y(), horizon.x()) + index * step;
                auto direction = Geom::Point(std::cos(theta), std::sin(theta)) * linear;
                if (direction.length() > 1e-9) {
                    result.push_back({vp, direction.normalized(), cutoff, index % major_interval == 0});
                }
            }
        }
        const auto world_origin = origin * transform;
        for (int axis = points; axis < 3; ++axis) {
            const auto direction = (axis == 1 ? horizon : Geom::rot90(horizon)) * linear;
            auto normal = (axis == 1 ? Geom::rot90(horizon) : horizon) * std::max(spacing, 1e-6) * linear;
            if (normal.length() < 1e-9 || direction.length() < 1e-9) {
                continue;
            }
            const auto unit = Geom::rot90(direction.normalized());
            auto pitch = Geom::dot(normal, unit);
            if (!std::isfinite(pitch) || std::abs(pitch) < 1e-12) {
                continue;
            }
            auto stride = 1.0;
            while (visible_only && std::abs(pitch * stride) < 8.0) {
                stride *= 2;
            }
            normal *= stride;
            pitch *= stride;
            double low = Geom::infinity();
            double high = -Geom::infinity();
            for (int corner = 0; corner < 4; ++corner) {
                const auto index = Geom::dot(bounds.corner(corner) - world_origin, unit) / pitch;
                low = std::min(low, index);
                high = std::max(high, index);
            }
            if (!std::isfinite(low) || !std::isfinite(high) || std::abs(low) > 1e12 || std::abs(high) > 1e12 ||
                high - low > 10000) {
                continue;
            }
            for (double index = std::floor(low); index <= std::ceil(high); ++index) {
                result.push_back({world_origin + index * normal, direction.normalized(), 0,
                                  std::fmod(index * stride, major_interval) == 0});
            }
        }
        const auto horizon_vector = horizon * linear;
        if (horizon_vector.length() > 1e-9) {
            result.push_back({vanishing_points[0] * transform, horizon_vector.normalized(), 0, true, true});
        }
        return result;
    }
};

} // namespace Inkscape

#endif
