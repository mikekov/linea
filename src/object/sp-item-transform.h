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

#include <2geom/forward.h>

class SPItem;

Geom::Affine get_scale_transform_for_uniform_stroke(const Geom::Rect& bbox_visual, double stroke_x, double stroke_y,
                                                    bool transform_stroke, bool preserve, double x0, double y0,
                                                    double x1, double y1);
Geom::Affine get_scale_transform_for_variable_stroke(const Geom::Rect& bbox_visual, const Geom::Rect& bbox_geom,
                                                     bool transform_stroke, bool preserve, double x0, double y0,
                                                     double x1, double y1);
Geom::Rect get_visual_bbox(const Geom::OptRect& initial_geom_bbox, const Geom::Affine& abs_affine,
                           const double initial_strokewidth, const bool transform_stroke);

#endif // SEEN_SP_ITEM_TRANSFORM_H
