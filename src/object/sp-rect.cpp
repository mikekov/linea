// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * SVG <rect> implementation
 *
 * Authors:
 *   Lauris Kaplinski <lauris@kaplinski.com>
 *   bulia byak <buliabyak@users.sf.net>
 *
 * Copyright (C) 1999-2002 Lauris Kaplinski
 * Copyright (C) 2000-2001 Ximian, Inc.
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "sp-rect.h"

#include <glibmm/i18n.h>

#include "attributes.h"
#include "display/drawing-shape.h"
#include "document.h"
#include "path/path-curve.h"
#include "preferences.h"
#include "snap-candidate.h"
#include "snap-preferences.h"
#include "sp-guide.h"
#include "style.h"
#include "svg/svg.h"

#define noRECT_VERBOSE

// #define OBJECT_TRACE

SPRect::SPRect()
    : SPShape()
    , type(SP_GENERIC_RECT_UNDEFINED) {}

SPRect::~SPRect() = default;

/*
 * Ellipse and rects are the only SP object who's repr element tag name changes
 * during it's lifetime. During undo and redo these changes can cause
 * the SP object to become unstuck from the repr's true state.
 */
void SPRect::tag_name_changed(const gchar* oldname, const gchar* newname) {
    const std::string typeString = newname;
    if (typeString == "svg:rect") {
        type = SP_GENERIC_RECT;
    } else if (typeString == "svg:path") {
        type = SP_GENERIC_PATH;
    }
}

void SPRect::build(SPDocument* doc, Inkscape::XML::Node* repr) {
#ifdef OBJECT_TRACE
    objectTrace("SPRect::build");
#endif

    SPShape::build(doc, repr);

    this->readAttr(SPAttr::X);
    this->readAttr(SPAttr::Y);
    this->readAttr(SPAttr::WIDTH);
    this->readAttr(SPAttr::HEIGHT);
    this->readAttr(SPAttr::RX);
    this->readAttr(SPAttr::RY);

#ifdef OBJECT_TRACE
    objectTrace("SPRect::build", false);
#endif
}

void SPRect::set(SPAttr key, const gchar* value) {
#ifdef OBJECT_TRACE
    std::stringstream temp;
    temp << "SPRect::set: " << sp_attribute_name(key) << " " << (value ? value : "null");
    objectTrace(temp.str());
#endif

    /* fixme: We need real error processing some time */

    // We must update the SVGLengths immediately or nodes may be misplaced after they are moved.
    const double w = viewport.width();
    const double h = viewport.height();
    const double em = style->font_size.computed;
    const double ex = em * 0.5;

    switch (key) {
        case SPAttr::X:
            this->x.readOrUnset(value);
            this->x.update(em, ex, w);
            this->requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
            break;

        case SPAttr::Y:
            this->y.readOrUnset(value);
            this->y.update(em, ex, h);
            this->requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
            break;

        case SPAttr::WIDTH:
            if (!this->width.read(value) || this->width.value < 0.0) {
                this->width.unset();
            }
            this->width.update(em, ex, w);
            this->requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
            break;

        case SPAttr::HEIGHT:
            if (!this->height.read(value) || this->height.value < 0.0) {
                this->height.unset();
            }
            this->height.update(em, ex, h);
            this->requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
            break;

        case SPAttr::RX:
            if (!this->rx.read(value) || this->rx.value <= 0.0) {
                this->rx.unset();
            }
            this->rx.update(em, ex, w);
            this->requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
            break;

        case SPAttr::RY:
            if (!this->ry.read(value) || this->ry.value <= 0.0) {
                this->ry.unset();
            }
            this->ry.update(em, ex, h);
            this->requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
            break;

        default:
            SPShape::set(key, value);
            break;
    }
#ifdef OBJECT_TRACE
    objectTrace("SPRect::set", false);
#endif
}

void SPRect::update(SPCtx* ctx, unsigned int flags) {
#ifdef OBJECT_TRACE
    objectTrace("SPRect::update", true, flags);
#endif

    if (flags & (SP_OBJECT_MODIFIED_FLAG | SP_OBJECT_STYLE_MODIFIED_FLAG | SP_OBJECT_VIEWPORT_MODIFIED_FLAG)) {
        const SPItemCtx* ictx = reinterpret_cast<const SPItemCtx*>(ctx);

        const double w = ictx->viewport.width();
        const double h = ictx->viewport.height();
        const double em = style->font_size.computed;
        const double ex = 0.5 * em; // fixme: get x height from pango or libnrtype.

        this->x.update(em, ex, w);
        this->y.update(em, ex, h);
        this->width.update(em, ex, w);
        this->height.update(em, ex, h);
        this->rx.update(em, ex, w);
        this->ry.update(em, ex, h);
        this->set_shape();

        flags &=
            ~SP_OBJECT_USER_MODIFIED_FLAG_B; // since we change the description, it's not a "just translation" anymore
    }

    SPShape::update(ctx, flags);
#ifdef OBJECT_TRACE
    objectTrace("SPRect::update", false, flags);
#endif
}

Inkscape::XML::Node* SPRect::write(Inkscape::XML::Document* xml_doc, Inkscape::XML::Node* repr, guint flags) {
#ifdef OBJECT_TRACE
    objectTrace("SPRect::write", true, flags);
#endif
    GenericRectType new_type = SP_GENERIC_RECT;
    if (hasPathEffectOnClipOrMaskRecursive(this)) {
        new_type = SP_GENERIC_PATH;
    }
    if ((flags & SP_OBJECT_WRITE_BUILD) && !repr) {
        switch (new_type) {
            case SP_GENERIC_RECT:
                repr = xml_doc->createElement("svg:rect");
                break;
            case SP_GENERIC_PATH:
                repr = xml_doc->createElement("svg:path");
                break;
            default:
                std::cerr << "SPGenericRect::write(): unknown type." << std::endl;
        }
    }
    if (type != new_type) {
        switch (new_type) {
            case SP_GENERIC_RECT:
                repr->setCodeUnsafe(g_quark_from_string("svg:rect"));
                break;
            case SP_GENERIC_PATH:
                repr->setCodeUnsafe(g_quark_from_string("svg:path"));
                repr->setAttribute("sodipodi:type", "rect");
                break;
            default:
                std::cerr << "SPGenericRect::write(): unknown type." << std::endl;
        }
        type = new_type;
    }
    repr->setAttributeSvgLength("width", this->width);
    repr->setAttributeSvgLength("height", this->height);

    if (this->rx._set) {
        repr->setAttributeSvgLength("rx", this->rx);
    }

    if (this->ry._set) {
        repr->setAttributeSvgLength("ry", this->ry);
    }

    repr->setAttributeSvgLength("x", this->x);
    repr->setAttributeSvgLength("y", this->y);
    // write d=
    if (type == SP_GENERIC_PATH) {
        set_rect_path_attribute(repr); // include set_shape()
    } else {
        set_shape(); // evaluate curve
    }
    SPShape::write(xml_doc, repr, flags);

#ifdef OBJECT_TRACE
    objectTrace("SPRect::write", false, flags);
#endif

    return repr;
}

const char* SPRect::typeName() const {
    return "rect";
}

const char* SPRect::displayName() const {
    return _("Rectangle");
}

#define C1 0.554

/**
 * Build the rectangle's curve from resolved, clamped radii.
 */
static Geom::Path sp_rect_curve(double x, double y, double w, double h, double rx, double ry) {
    const double w2 = w / 2;
    const double h2 = h / 2;
    rx = std::min(rx, w2);
    ry = std::min(ry, h2);
    /* TODO: Handle negative rx or ry as per
     * http://www.w3.org/TR/SVG11/shapes.html#RectElementRXAttribute once Inkscape has proper error
     * handling (see http://www.w3.org/TR/SVG11/implnote.html#ErrorProcessing).
     */

    /* We don't use proper circular/elliptical arcs, but bezier curves can approximate a 90-degree
     * arc fairly well.
     */
    Geom::Path c;
    if (rx > 1e-18 && ry > 1e-18) {
        c.start({x + rx, y});

        if (rx < w2) {
            c.appendNew<Geom::LineSegment>(Geom::Point{x + w - rx, y});
        }

        c.appendNew<Geom::CubicBezier>(Geom::Point{x + w - rx * (1 - C1), y}, Geom::Point{x + w, y + ry * (1 - C1)},
                                       Geom::Point{x + w, y + ry});

        if (ry < h2) {
            c.appendNew<Geom::LineSegment>(Geom::Point{x + w, y + h - ry});
        }

        c.appendNew<Geom::CubicBezier>(Geom::Point{x + w, y + h - ry * (1 - C1)},
                                       Geom::Point{x + w - rx * (1 - C1), y + h}, Geom::Point{x + w - rx, y + h});

        if (rx < w2) {
            c.appendNew<Geom::LineSegment>(Geom::Point{x + rx, y + h});
        }

        c.appendNew<Geom::CubicBezier>(Geom::Point{x + rx * (1 - C1), y + h}, Geom::Point{x, y + h - ry * (1 - C1)},
                                       Geom::Point{x, y + h - ry});

        if (ry < h2) {
            c.appendNew<Geom::LineSegment>(Geom::Point{x, y + ry});
        }

        c.appendNew<Geom::CubicBezier>(Geom::Point{x, y + ry * (1 - C1)}, Geom::Point{x + rx * (1 - C1), y},
                                       Geom::Point{x + rx, y});
        c.close();
    } else {
        c = Geom::Path{Geom::Rect::from_xywh(x, y, w, h)};
    }
    return c;
}

void SPRect::set_shape() {
    if (checkBrokenPathEffect()) {
        return;
    }
    if ((this->height.computed < 1e-18) || (this->width.computed < 1e-18)) {
        this->setCurveInsync(nullptr);
        this->setCurveBeforeLPE(nullptr);
        return;
    }

    const double rx = this->rx._set ? this->rx.computed : (this->ry._set ? this->ry.computed : 0.0);
    const double ry = this->ry._set ? this->ry.computed : (this->rx._set ? this->rx.computed : 0.0);

    auto c = sp_rect_curve(this->x.computed, this->y.computed, this->width.computed,
                           this->height.computed, rx, ry);
    prepareShapeForLPE(std::move(c));
}

bool SPRect::set_rect_path_attribute(Inkscape::XML::Node* repr) {
    // Make sure our pathvector is up to date.
    this->set_shape();

    if (_curve) {
        repr->setAttribute("d", sp_svg_write_path(*_curve));
    } else {
        repr->removeAttribute("d");
    }

    return true;
}

void SPRect::modified(guint flags) {
    if (flags & (SP_OBJECT_MODIFIED_FLAG | SP_OBJECT_STYLE_MODIFIED_FLAG | SP_OBJECT_VIEWPORT_MODIFIED_FLAG)) {
        this->set_shape();
    }

    SPShape::modified(flags);
}

/* fixme: Think (Lauris) */

void SPRect::setPosition(gdouble x, gdouble y, gdouble width, gdouble height) {
    this->x = x;
    this->y = y;
    this->width = width;
    this->height = height;

    this->requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
}

void SPRect::setRx(bool set, gdouble value) {
    this->rx._set = set;

    if (set) {
        this->rx = value;
    }

    this->requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
}

void SPRect::setRy(bool set, gdouble value) {
    this->ry._set = set;

    if (set) {
        this->ry = value;
    }

    this->requestDisplayUpdate(SP_OBJECT_MODIFIED_FLAG);
}

void SPRect::update_patheffect(bool write) {
    if (type != SP_GENERIC_PATH && !cloned && hasPathEffectOnClipOrMaskRecursive(this)) {
        SPRect::write(document->getReprDoc(), getRepr(), SP_OBJECT_MODIFIED_FLAG);
    }
    SPShape::update_patheffect(write);
}

ItemTransformPlan SPRect::planTransformEmbedding(const Geom::Affine& transform, const TransformOptions&) {
    return ItemTransformPlan::axisScaled(transform);
}

Geom::Affine SPRect::applyTransformPlan(const ItemTransformPlan& plan) {
    const auto& xform = plan.transform;
    /* Calculate rect start in parent coords. */
    Geom::Point pos(Geom::Point(this->x.computed, this->y.computed) * xform);

    /* This function takes care of translation and scaling, we return whatever parts we can't
       handle. */
    const auto& ret = plan.residual;
    const double sw = plan.scale[Geom::X];
    const double sh = plan.scale[Geom::Y];

    /* Preserve units */
    this->width.scale(sw);
    this->height.scale(sh);

    if (this->rx._set) {
        this->rx.scale(sw);
    }

    if (this->ry._set) {
        this->ry.scale(sh);
    }

    /* Find start in item coords */
    pos = pos * ret.inverse();
    this->x = pos[Geom::X];
    this->y = pos[Geom::Y];

    this->set_shape();

    // Adjust stroke width
    this->adjust_stroke(plan.strokeScale(sqrt(fabs(sw * sh))));

    // Adjust pattern fill
    this->adjust_pattern(plan.paint_transform);

    // Adjust gradient fill
    this->adjust_gradient(plan.paint_transform);

    return ret;
}

bool SPRect::evaluatePreviewCurve(const ItemTransformPlan& plan, const TransformOptions& options,
                                  Geom::PathVector& replacement) const {
    // The affine path already reproduces scaled radii exactly; a replacement is
    // only needed when the corners must keep their document-space radii.
    if (!plan.embeds() || (!rx._set && !ry._set) || options.scale_rect_corners) {
        return false;
    }

    const auto& ret = plan.residual;
    const double sw = plan.scale[Geom::X];
    const double sh = plan.scale[Geom::Y];
    const double w = this->width.computed * sw;
    const double h = this->height.computed * sh;
    if (w < 1e-18 || h < 1e-18) {
        replacement = Geom::PathVector();
        return true;
    }

    // Radii are compensated like compensateRxRy() and then scaled like
    // applyTransformPlan(), matching the committed result.
    const auto relative = sp_item_transform_repr(const_cast<SPRect*>(this)).inverse() * plan.transform;
    const Geom::Point c(this->x.computed, this->y.computed);
    const double eX = SPRect::vectorStretch((c + Geom::Point(1, 0)) * this->transform,
                                            c * this->transform, relative);
    const double eY = SPRect::vectorStretch((c + Geom::Point(0, 1)) * this->transform,
                                            c * this->transform, relative);

    double nrx, nry;
    if (rx._set != ry._set) {
        const double r = std::max(rx.computed, ry.computed);
        nrx = r / eX * sw;
        nry = r / eY * sh;
    } else {
        nrx = rx.computed / eX * sw;
        nry = ry.computed / eY * sh;
    }

    const auto pos = Geom::Point(this->x.computed, this->y.computed) * plan.transform * ret.inverse();
    replacement = Geom::PathVector(sp_rect_curve(pos[Geom::X], pos[Geom::Y], w, h, nrx, nry));
    return true;
}

/**
Returns the ratio in which the vector from p0 to p1 is stretched by transform
 */
gdouble SPRect::vectorStretch(Geom::Point p0, Geom::Point p1, Geom::Affine xform) {
    if (p0 == p1) {
        return 0;
    }

    return (Geom::distance(p0 * xform, p1 * xform) / Geom::distance(p0, p1));
}

void SPRect::setVisibleRx(gdouble rx) {
    if (rx == 0) {
        this->rx.unset();
    } else {
        this->rx = rx / SPRect::vectorStretch(Geom::Point(this->x.computed + 1, this->y.computed),
                                              Geom::Point(this->x.computed, this->y.computed), this->i2doc_affine());
    }

    this->updateRepr();
}

void SPRect::setVisibleRy(gdouble ry) {
    if (ry == 0) {
        this->ry.unset();
    } else {
        this->ry = ry / SPRect::vectorStretch(Geom::Point(this->x.computed, this->y.computed + 1),
                                              Geom::Point(this->x.computed, this->y.computed), this->i2doc_affine());
    }

    this->updateRepr();
}

gdouble SPRect::getVisibleRx() const {
    if (!this->rx._set) {
        return 0;
    }

    return this->rx.computed * SPRect::vectorStretch(Geom::Point(this->x.computed + 1, this->y.computed),
                                                     Geom::Point(this->x.computed, this->y.computed),
                                                     this->i2doc_affine());
}

gdouble SPRect::getVisibleRy() const {
    if (!this->ry._set) {
        return 0;
    }

    return this->ry.computed * SPRect::vectorStretch(Geom::Point(this->x.computed, this->y.computed + 1),
                                                     Geom::Point(this->x.computed, this->y.computed),
                                                     this->i2doc_affine());
}

Geom::Rect SPRect::getRect() const {
    Geom::Point p0 = Geom::Point(this->x.computed, this->y.computed);
    Geom::Point p2 = Geom::Point(this->x.computed + this->width.computed, this->y.computed + this->height.computed);

    return Geom::Rect(p0, p2);
}

std::pair<double, double> SPRect::compensatedRadii(const Geom::Affine& xform) const {
    if (this->rx.computed == 0 && this->ry.computed == 0) {
        return {this->rx.computed, this->ry.computed}; // nothing to compensate
    }

    // test unit vectors to find out compensation:
    Geom::Point c(this->x.computed, this->y.computed);
    Geom::Point cx = c + Geom::Point(1, 0);
    Geom::Point cy = c + Geom::Point(0, 1);

    // apply previous transform if any
    c *= this->transform;
    cx *= this->transform;
    cy *= this->transform;

    // find out stretches that we need to compensate
    const double eX = SPRect::vectorStretch(cx, c, xform);
    const double eY = SPRect::vectorStretch(cy, c, xform);

    // If only one of the radii is set, set both radii so they have the same visible length
    // This is needed because if we just set them the same length in SVG, they might end up unequal because of transform
    if (this->rx._set != this->ry._set) {
        const double r = std::max(this->rx.computed, this->ry.computed);
        return {r / eX, r / eY};
    }
    return {this->rx.computed / eX, this->ry.computed / eY};
}

void SPRect::compensateRxRy(Geom::Affine xform) {
    const auto [nrx, nry] = compensatedRadii(xform);
    this->rx = nrx;
    this->ry = nry;

    // Note that a radius may end up larger than half-side if the rect is scaled down;
    // that's ok because this preserves the intended radii in case the rect is enlarged again,
    // and set_shape will take care of trimming too large radii when generating d=
}

void SPRect::applyCompensationPreview(const Geom::Affine& relative, const TransformOptions& options) {
    SPShape::applyCompensationPreview(relative, options);
    if (options.scale_rect_corners) return;
    Geom::PathVector replacement;
    if (previewCompensatedCorners(relative, replacement)) {
        auto curve = std::make_shared<const Geom::PathVector>(std::move(replacement));
        for (auto& v : views) {
            if (auto shape_view = cast<Inkscape::DrawingShape>(v.drawingitem.get())) {
                shape_view->setPath(curve);
            }
        }
    }
}

bool SPRect::previewCompensatedCorners(const Geom::Affine& xform, Geom::PathVector& replacement) const {
    if ((!this->rx._set && !this->ry._set) || this->width.computed < 1e-18 ||
        this->height.computed < 1e-18) {
        return false;
    }
    const auto [nrx, nry] = compensatedRadii(xform);
    if (Geom::are_near(nrx, this->rx.computed) && Geom::are_near(nry, this->ry.computed)) {
        return false;
    }
    replacement = Geom::PathVector(sp_rect_curve(this->x.computed, this->y.computed,
                                               this->width.computed, this->height.computed, nrx, nry));
    return true;
}

void SPRect::setVisibleWidth(gdouble width) {
    this->width = width / SPRect::vectorStretch(Geom::Point(this->x.computed + 1, this->y.computed),
                                                Geom::Point(this->x.computed, this->y.computed), this->i2doc_affine());

    this->updateRepr();
}

void SPRect::setVisibleHeight(gdouble height) {
    this->height =
        height / SPRect::vectorStretch(Geom::Point(this->x.computed, this->y.computed + 1),
                                       Geom::Point(this->x.computed, this->y.computed), this->i2doc_affine());

    this->updateRepr();
}

gdouble SPRect::getVisibleWidth() const {
    if (!this->width._set) {
        return 0;
    }

    return this->width.computed * SPRect::vectorStretch(Geom::Point(this->x.computed + 1, this->y.computed),
                                                        Geom::Point(this->x.computed, this->y.computed),
                                                        this->i2doc_affine());
}

gdouble SPRect::getVisibleHeight() const {
    if (!this->height._set) {
        return 0;
    }

    return this->height.computed * SPRect::vectorStretch(Geom::Point(this->x.computed, this->y.computed + 1),
                                                         Geom::Point(this->x.computed, this->y.computed),
                                                         this->i2doc_affine());
}

void SPRect::snappoints(std::vector<Inkscape::SnapCandidatePoint>& p,
                        const Inkscape::SnapPreferences* snapprefs) const {
    /* This method overrides sp_shape_snappoints, which is the default for any shape. The default method
    returns all eight points along the path of a rounded rectangle, but not the real corners. Snapping
    the startpoint and endpoint of each rounded corner is not very useful and really confusing. Instead
    we could snap either the real corners, or not snap at all. Bulia Byak opted to snap the real corners,
    but it should be noted that this might be confusing in some cases with relatively large radii. With
    small radii though the user will easily understand which point is snapping. */

    const Geom::Affine i2dt(this->i2dt_affine());

    Geom::Point p0 = Geom::Point(this->x.computed, this->y.computed) * i2dt;
    Geom::Point p1 = Geom::Point(this->x.computed, this->y.computed + this->height.computed) * i2dt;
    Geom::Point p2 =
        Geom::Point(this->x.computed + this->width.computed, this->y.computed + this->height.computed) * i2dt;
    Geom::Point p3 = Geom::Point(this->x.computed + this->width.computed, this->y.computed) * i2dt;

    if (snapprefs->isTargetSnappable(Inkscape::SNAPTARGET_RECT_CORNER)) {
        p.emplace_back(p0, Inkscape::SNAPSOURCE_RECT_CORNER, Inkscape::SNAPTARGET_RECT_CORNER);
        p.emplace_back(p1, Inkscape::SNAPSOURCE_RECT_CORNER, Inkscape::SNAPTARGET_RECT_CORNER);
        p.emplace_back(p2, Inkscape::SNAPSOURCE_RECT_CORNER, Inkscape::SNAPTARGET_RECT_CORNER);
        p.emplace_back(p3, Inkscape::SNAPSOURCE_RECT_CORNER, Inkscape::SNAPTARGET_RECT_CORNER);
    }

    if (snapprefs->isTargetSnappable(Inkscape::SNAPTARGET_LINE_MIDPOINT)) {
        p.emplace_back((p0 + p1) / 2, Inkscape::SNAPSOURCE_LINE_MIDPOINT, Inkscape::SNAPTARGET_LINE_MIDPOINT);
        p.emplace_back((p1 + p2) / 2, Inkscape::SNAPSOURCE_LINE_MIDPOINT, Inkscape::SNAPTARGET_LINE_MIDPOINT);
        p.emplace_back((p2 + p3) / 2, Inkscape::SNAPSOURCE_LINE_MIDPOINT, Inkscape::SNAPTARGET_LINE_MIDPOINT);
        p.emplace_back((p3 + p0) / 2, Inkscape::SNAPSOURCE_LINE_MIDPOINT, Inkscape::SNAPTARGET_LINE_MIDPOINT);
    }

    if (snapprefs->isTargetSnappable(Inkscape::SNAPTARGET_OBJECT_MIDPOINT)) {
        p.emplace_back((p0 + p2) / 2, Inkscape::SNAPSOURCE_OBJECT_MIDPOINT, Inkscape::SNAPTARGET_OBJECT_MIDPOINT);
    }
}

void SPRect::convert_to_guides() const {
    Inkscape::Preferences* prefs = Inkscape::Preferences::get();

    if (!prefs->getBool("/tools/shapes/rect/convertguides", true)) {
        // Use bounding box instead of edges
        SPShape::convert_to_guides();
        return;
    }

    std::list<std::pair<Geom::Point, Geom::Point>> pts;

    const Geom::Affine i2dt(this->i2dt_affine());

    Geom::Point A1(Geom::Point(this->x.computed, this->y.computed) * i2dt);
    Geom::Point A2(Geom::Point(this->x.computed, this->y.computed + this->height.computed) * i2dt);
    Geom::Point A3(Geom::Point(this->x.computed + this->width.computed, this->y.computed + this->height.computed) *
                   i2dt);
    Geom::Point A4(Geom::Point(this->x.computed + this->width.computed, this->y.computed) * i2dt);

    pts.emplace_back(A1, A2);
    pts.emplace_back(A2, A3);
    pts.emplace_back(A3, A4);
    pts.emplace_back(A4, A1);

    sp_guide_pt_pairs_to_guides(this->document, pts);
}
