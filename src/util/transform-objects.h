// SPDX-License-Identifier: GPL-2.0-or-later
//
// Stand-alone selection transformation operations
//

#ifndef INKSCAPE_TRANSFORM_OBJECT_H
#define INKSCAPE_TRANSFORM_OBJECT_H

// Transformation helpers.
// These functions operate on the current selection.

#include <2geom/affine.h>

class SPDesktop;
class SPItem;
struct TransformOptions;

namespace Geom {
class Rect;
}
namespace Inkscape {
class Selection;
class ObjectSet;
} // namespace Inkscape

struct SelectionTransformRequest {
    bool matrix_mode = false;
    bool replace_matrix = false;
    bool duplicate = false;
    bool separately = false;
    bool relative_move = true;
    double move_x = 0;
    double move_y = 0;
    double angle = 0;
    double scale_x = 100;
    double scale_y = 100;
    double skew_x = 0;
    double skew_y = 0;
    Geom::Affine matrix;
};

Geom::Affine item_transform_from_desktop(const SPItem& item, const Geom::Affine& i2dt);
void transform_selection(SPDesktop* desktop, const SelectionTransformRequest& request);
bool selection_scales_stroke(Inkscape::ObjectSet& selection, const Geom::Affine& affine,
                             const TransformOptions& options);
Geom::Affine get_selection_scale_transform(Inkscape::ObjectSet& selection, const Geom::Rect& bbox,
                                           const Geom::Rect& geometric, const TransformOptions& options, double x0,
                                           double y0, double x1, double y1);

enum class SkewUnits {
    Percent,      // values are in percent (e.g., 10 = 10%)
    AngleRadians, // values are angles in radians which are converted with tan()
    Absolute      // values are unitless skew factors directly applied
};

// Move by (x, y). If relative == false, (x, y) are absolute top-left coordinates of bbox.
// If apply_separately == true, objects are shifted individually in a chained manner when relative==true,
// otherwise each item is positioned relative to its own bbox.
void transform_move(Inkscape::Selection* selection, double x, double y, bool relative, bool apply_separately,
                    double yaxisdir);

// Scale to new width/height if is_percent == false, or by percent if true.
// If apply_separately == true, scaling is applied per-item around each item's center.
void transform_scale(Inkscape::ObjectSet* selection, double sx, double sy, bool is_percent, bool apply_separately,
                     bool transform_stroke, bool preserve);
void transform_scale(Inkscape::ObjectSet* selection, double sx, double sy, bool is_percent, bool apply_separately,
                     const TransformOptions& options);

// Rotate by angle_degrees around selection center (or item centers when apply_separately == true).
void transform_rotate(Inkscape::Selection* selection, double angle_degrees, bool apply_separately);
void transform_rotate(Inkscape::Selection* selection, double angle_degrees, bool apply_separately,
                      const TransformOptions& options);

// Skew by hx, hy according to units. yaxisdir is typically desktop->yaxisdir().
void transform_skew(Inkscape::Selection* selection, double hx, double hy, SkewUnits units, bool apply_separately,
                    double yaxisdir);
void transform_skew(Inkscape::Selection* selection, double hx, double hy, SkewUnits units, bool apply_separately,
                    double yaxisdir, const TransformOptions& options);

// Apply affine matrix. If replace_matrix == true, replace each item's transform; otherwise post-multiply.
void transform_apply_matrix(Inkscape::Selection* selection, const Geom::Affine& affine, bool replace_matrix);
void transform_apply_matrix(Inkscape::Selection* selection, const Geom::Affine& affine, bool replace_matrix,
                            const TransformOptions& options);

#endif // INKSCAPE_TRANSFORM_OBJECT_H
