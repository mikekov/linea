// SPDX-License-Identifier: GPL-2.0-or-later
//

#include "transform-objects.h"

#include <algorithm>
#include <glibmm/i18n.h>
#include <2geom/rect.h>
#include <2geom/transforms.h>

#include "desktop.h"
#include "document-undo.h"
#include "document.h"
#include "object/algorithms/bboxsort.h"
#include "object/sp-item-transform.h"
#include "preferences.h"
#include "selection.h"
#include "util-string/context-string.h"

using namespace Inkscape;

Geom::Affine item_transform_from_desktop(const SPItem& item, const Geom::Affine& i2dt) {
    Geom::Affine dt2p; /* desktop to item parent transform */
    if (item.parent) {
        dt2p = static_cast<SPItem*>(item.parent)->i2dt_affine().inverse();
    } else {
        dt2p = item.document->dt2doc();
    }
    return i2dt * dt2p;
}

void transform_move(Inkscape::Selection* selection, double x, double y, bool relative, bool apply_separately,
                    double yaxisdir) {
    if (!selection || selection->isEmpty()) return;

    // If relative, Y is specified in screen coordinates (UI); adapt to document y-axis direction
    if (relative) {
        y *= yaxisdir;
    }

    if (!apply_separately) {
        if (relative) {
            selection->moveRelative(x, y);
        } else {
            Geom::OptRect bbox = selection->preferredBounds();
            if (bbox) {
                selection->moveRelative(x - bbox->min()[Geom::X], y - bbox->min()[Geom::Y]);
            }
        }
    } else {
        if (relative) {
            // shift each object relatively to the previous one
            auto selected = selection->items_vector();
            if (selected.empty()) return;

            if (fabs(x) > 1e-6) {
                std::vector<BBoxSort> sorted;
                for (auto item : selected) {
                    Geom::OptRect bbox = item->desktopPreferredBounds();
                    if (bbox) {
                        sorted.emplace_back(item, *bbox, Geom::X, x > 0 ? 1. : 0., x > 0 ? 0. : 1.);
                    }
                }
                std::stable_sort(sorted.begin(), sorted.end());

                double move = x;
                for (auto it = sorted.begin(); it < sorted.end(); ++it) {
                    it->item->move_rel(Geom::Translate(move, 0));
                    move += x;
                }
            }
            if (fabs(y) > 1e-6) {
                std::vector<BBoxSort> sorted;
                for (auto item : selected) {
                    Geom::OptRect bbox = item->desktopPreferredBounds();
                    if (bbox) {
                        sorted.emplace_back(item, *bbox, Geom::Y, y > 0 ? 1. : 0., y > 0 ? 0. : 1.);
                    }
                }
                std::stable_sort(sorted.begin(), sorted.end());

                double move = y;
                for (auto it = sorted.begin(); it < sorted.end(); ++it) {
                    it->item->move_rel(Geom::Translate(0, move));
                    move += y;
                }
            }
        } else {
            // absolute positioning per selection bbox (preserve previous behavior)
            Geom::OptRect bbox = selection->preferredBounds();
            if (bbox) {
                selection->moveRelative(x - bbox->min()[Geom::X], y - bbox->min()[Geom::Y]);
            }
        }
    }
}

bool selection_scales_stroke(ObjectSet& selection, const Geom::Affine& affine, const TransformOptions& options) {
    if (!options.scale_stroke || !options.preserve_native_stroke) return options.scale_stroke;
    return !std::ranges::all_of(selection.items(), [&](SPItem* item) {
        const auto i2dt = item->i2dt_affine();
        return !i2dt.isSingular() &&
               item->planTransform(i2dt * affine * i2dt.inverse() * item->transform, options).stroke_scale.has_value();
    });
}

Geom::Affine get_selection_scale_transform(ObjectSet& selection, const Geom::Rect& bbox, const Geom::Rect& geometric,
                                           const TransformOptions& options, double x0, double y0, double x1,
                                           double y1) {
    const auto geometric_scaler = get_scale_transform_for_uniform_stroke(geometric, 0, 0, false, false, x0, y0, x1, y1);
    if (bbox == geometric) return geometric_scaler;
    const bool transform_stroke = selection_scales_stroke(selection, geometric_scaler, options);
    return get_scale_transform_for_variable_stroke(bbox, geometric, transform_stroke, options.preserve_transform, x0,
                                                   y0, x1, y1);
}

void transform_scale(Inkscape::ObjectSet* selection, double sx, double sy, bool is_percent, bool apply_separately,
                     bool transform_stroke, bool preserve) {
    auto options = TransformOptions::forGeometryTransform();
    options.scale_stroke = transform_stroke;
    options.preserve_transform = preserve;
    transform_scale(selection, sx, sy, is_percent, apply_separately, options);
}

void transform_scale(Inkscape::ObjectSet* selection, double sx, double sy, bool is_percent, bool apply_separately,
                     const TransformOptions& options) {
    if (!selection || selection->isEmpty()) return;

    auto resize = [&](ObjectSet& objects) {
        const auto bbox = objects.preferredBounds();
        const auto geometric = objects.geometricBounds();
        if (!bbox || !geometric) return;
        const double width = is_percent ? sx / 100 * bbox->width() : sx;
        const double height = is_percent ? sy / 100 * bbox->height() : sy;
        const auto center = bbox->midpoint();
        const auto scaler =
            get_selection_scale_transform(objects, *bbox, *geometric, options, center[0] - width / 2,
                                          center[1] - height / 2, center[0] + width / 2, center[1] + height / 2);
        objects.applyAffine(scaler, options);
    };
    if (apply_separately) {
        for (auto item : selection->items_vector()) {
            ObjectSet objects(selection->document());
            objects.set(item);
            resize(objects);
        }
    } else {
        resize(*selection);
    }
}

static void apply_centered_transform(ObjectSet& objects, const Geom::Point& center, const Geom::Affine& affine,
                                     const TransformOptions& options) {
    objects.applyAffine(Geom::Translate(-center) * affine * Geom::Translate(center), options);
}

static void apply_item_transform(SPItem* item, const Geom::Affine& affine, const TransformOptions& options) {
    ObjectSet objects(item->document);
    objects.set(item);
    apply_centered_transform(objects, item->getCenter(), affine, options);
}

void transform_rotate(Inkscape::Selection* selection, double angle_degrees, bool apply_separately) {
    transform_rotate(selection, angle_degrees, apply_separately, TransformOptions::forGeometryTransform());
}

void transform_rotate(Inkscape::Selection* selection, double angle_degrees, bool apply_separately,
                      const TransformOptions& options) {
    if (!selection || selection->isEmpty()) return;

    if (apply_separately) {
        auto tmp = selection->items();
        for (auto item : tmp) {
            apply_item_transform(item, Geom::Rotate::from_degrees(angle_degrees), options);
        }
    } else {
        std::optional<Geom::Point> center = selection->center();
        if (center) {
            apply_centered_transform(*selection, *center, Geom::Rotate::from_degrees(angle_degrees), options);
        }
    }
}

static Geom::Affine skew_transform(double x, double y) {
    return Geom::Affine(1, y, x, 1, 0, 0);
}

void transform_skew(Inkscape::Selection* selection, double hx, double hy, SkewUnits units, bool apply_separately,
                    double yaxisdir) {
    transform_skew(selection, hx, hy, units, apply_separately, yaxisdir, TransformOptions::forGeometryTransform());
}

void transform_skew(Inkscape::Selection* selection, double hx, double hy, SkewUnits units, bool apply_separately,
                    double yaxisdir, const TransformOptions& options) {
    if (!selection || selection->isEmpty()) return;

    if (units == SkewUnits::Percent) {
        hy *= yaxisdir; // match UI behavior for vertical direction
        if (fabs(0.01 * hx * 0.01 * hy - 1.0) < Geom::EPSILON) {
            selection->desktop()->messageStack()->flash(Inkscape::WARNING_MESSAGE,
                                                        _("Transform matrix is singular, <b>not used</b>."));
            return;
        }
        if (apply_separately) {
            auto items = selection->items();
            for (auto item : items) {
                apply_item_transform(item, skew_transform(0.01 * hx, 0.01 * hy), options);
            }
        } else {
            std::optional<Geom::Point> center = selection->center();
            if (center) {
                apply_centered_transform(*selection, *center, skew_transform(0.01 * hx, 0.01 * hy), options);
            }
        }
    } else if (units == SkewUnits::AngleRadians) {
        double angleX = hx;
        double angleY = hy;
        if ((fabs(angleX - angleY + M_PI / 2) < Geom::EPSILON) || (fabs(angleX - angleY - M_PI / 2) < Geom::EPSILON) ||
            (fabs((angleX - angleY) / 3 + M_PI / 2) < Geom::EPSILON) ||
            (fabs((angleX - angleY) / 3 - M_PI / 2) < Geom::EPSILON)) {
            selection->desktop()->messageStack()->flash(Inkscape::WARNING_MESSAGE,
                                                        _("Transform matrix is singular, <b>not used</b>."));
            return;
        }
        double skewX = tan(angleX);
        double skewY = tan(angleY);
        if (apply_separately) {
            auto items = selection->items();
            for (auto item : items) {
                apply_item_transform(item, skew_transform(skewX, skewY), options);
            }
        } else {
            std::optional<Geom::Point> center = selection->center();
            if (center) {
                apply_centered_transform(*selection, *center, skew_transform(skewX, skewY), options);
            }
        }
    } else { // Absolute (linear) displacement inputs
        double x = hx;
        double y = hy * yaxisdir;
        if (apply_separately) {
            auto items = selection->items();
            for (auto item : items) {
                Geom::OptRect bbox = item->desktopPreferredBounds();
                if (!bbox) continue;
                double height = bbox->height();
                double width = bbox->width();
                if (fabs(x / height * y / width - 1.0) < Geom::EPSILON) {
                    selection->desktop()->messageStack()->flash(Inkscape::WARNING_MESSAGE,
                                                                _("Transform matrix is singular, <b>not used</b>."));
                    return;
                }
                apply_item_transform(item, skew_transform(x / height, y / width), options);
            }
        } else {
            std::optional<Geom::Point> center = selection->center();
            Geom::OptRect bbox = selection->preferredBounds();
            if (center && bbox) {
                double height = bbox->height();
                double width = bbox->width();
                if (fabs(x / height * y / width - 1.0) < Geom::EPSILON) {
                    selection->desktop()->messageStack()->flash(Inkscape::WARNING_MESSAGE,
                                                                _("Transform matrix is singular, <b>not used</b>."));
                    return;
                }
                apply_centered_transform(*selection, *center, skew_transform(x / height, y / width), options);
            }
        }
    }
}

void transform_apply_matrix(Inkscape::Selection* selection, const Geom::Affine& affine, bool replace_matrix) {
    transform_apply_matrix(selection, affine, replace_matrix, TransformOptions::fromPreferences());
}

void transform_apply_matrix(Inkscape::Selection* selection, const Geom::Affine& affine, bool replace_matrix,
                            const TransformOptions& options) {
    if (!selection || selection->isEmpty()) return;

    if (affine.isSingular()) {
        selection->desktop()->messageStack()->flash(Inkscape::WARNING_MESSAGE,
                                                    _("Transform matrix is singular, <b>not used</b>."));
        return;
    }

    if (replace_matrix) {
        auto tmp = selection->items();
        for (auto item : tmp) {
            item->set_item_transform(affine);
            item->updateRepr();
        }
    } else {
        // post-multiply each object's transform
        selection->applyAffine(affine, options);
    }
}

void transform_selection(SPDesktop* desktop, const SelectionTransformRequest& request) {
    if (!desktop) return;
    auto selection = desktop->getSelection();
    if (!selection || selection->isEmpty()) return;
    const auto options = TransformOptions::forGeometryTransform();
    if (request.duplicate) {
        selection->duplicate();
    }
    if (request.matrix_mode) {
        transform_apply_matrix(selection, request.matrix, request.replace_matrix, options);
        DocumentUndo::done(desktop->getDocument(),
                           request.duplicate ? RC_("Undo", "Duplicate selection and edit transformation matrix")
                                             : RC_("Undo", "Edit transformation matrix"),
                           "dialog-transform");
        return;
    }
    bool changed = false;
    if (!request.relative_move || request.move_x != 0 || request.move_y != 0) {
        transform_move(selection, request.move_x, request.move_y, request.relative_move, request.separately,
                       desktop->yaxisdir());
        changed = true;
    }
    if (request.angle != 0) {
        transform_rotate(selection, request.angle, request.separately, options);
        changed = true;
    }
    if (request.scale_x != 100 || request.scale_y != 100) {
        transform_scale(selection, request.scale_x, request.scale_y, true, request.separately, options);
        changed = true;
    }
    if (request.skew_x != 0 || request.skew_y != 0) {
        transform_skew(selection, request.skew_x, request.skew_y, SkewUnits::Absolute, request.separately,
                       desktop->yaxisdir(), options);
        changed = true;
    }
    if (changed) {
        DocumentUndo::done(desktop->getDocument(),
                           request.duplicate ? RC_("Undo", "Duplicate and transform selection")
                                             : RC_("Undo", "Transform selection"),
                           "dialog-transform");
    }
}
