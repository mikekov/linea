// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * TODO: insert short description here
 *//*
 * Authors: see git history
 *
 * Copyright (C) 2018 Authors
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */
#ifndef SEEN_SP_ITEM_TRANSFORM_H
#define SEEN_SP_ITEM_TRANSFORM_H

#include <optional>
#include <2geom/affine.h>
#include <2geom/forward.h>
#include <2geom/point.h>

class SPItem;

struct TransformOptions {
    bool preserve_transform : 1 = false;
    bool scale_stroke : 1 = true;
    bool preserve_native_stroke : 1 = false;
    bool scale_rect_corners : 1 = true;
    bool transform_gradient : 1 = true;
    bool transform_pattern : 1 = true;
    bool transform_hatch : 1 = true;
    bool svg2_text : 1 = true;

    /// SP_CLONE_COMPENSATION_* override for uses/offsets listening to this
    /// transform; unset falls back to the document override, then the
    /// "/options/clonecompensation/value" preference.
    std::optional<int> clone_compensation;

    static TransformOptions fromPreferences();
    static TransformOptions forGeometryTransform();
};

struct ItemTransformPlan {
    enum class Geometry { Retain, Transform, Rebuild, External };
    enum class Stroke { None, Dormant, Painted, Hairline };

    Geom::Affine transform;
    Geom::Affine residual;
    Geom::Affine paint_transform;
    Geom::Point scale{1, 1};
    Geometry geometry = Geometry::Retain;
    Stroke stroke = Stroke::None;
    bool invoke = true;
    bool consume_optimization = false;
    TransformOptions options;
    std::optional<double> stroke_scale;

    double strokeScale(double absorbed_scale) const { return stroke_scale.value_or(absorbed_scale); }
    bool embeds() const { return geometry != Geometry::Retain; }
    Geom::Affine storedTransform() const;
    std::optional<Geom::Affine> absorbedTransform() const;

    static ItemTransformPlan retained(const Geom::Affine& transform);
    static ItemTransformPlan transformed(const Geom::Affine& transform);
    static ItemTransformPlan axisScaled(const Geom::Affine& transform);
    static ItemTransformPlan uniformlyScaled(const Geom::Affine& transform, double scale,
                                            bool keep_translation = false, double normalization_floor = 1e-9);
};

Geom::Scale clamp_resize_scale(Geom::Scale scale, const Geom::Point& size);

Geom::Affine get_scale_transform_for_uniform_stroke(const Geom::Rect& bbox_visual, double stroke_x, double stroke_y,
                                                    bool transform_stroke, bool preserve, double x0, double y0,
                                                    double x1, double y1);
Geom::Affine get_scale_transform_for_variable_stroke(const Geom::Rect& bbox_visual, const Geom::Rect& bbox_geom,
                                                     bool transform_stroke, bool preserve, double x0, double y0,
                                                     double x1, double y1);
Geom::Rect get_visual_bbox(const Geom::OptRect& initial_geom_bbox, const Geom::Affine& abs_affine,
                           const double initial_strokewidth, const bool transform_stroke);

#endif // SEEN_SP_ITEM_TRANSFORM_H
