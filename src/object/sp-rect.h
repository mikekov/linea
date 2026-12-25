// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef SEEN_SP_RECT_H
#define SEEN_SP_RECT_H

/*
 * SVG <rect> implementation
 *
 * Authors:
 *   Lauris Kaplinski <lauris@kaplinski.com>
 *   Abhishek Sharma
 *
 * Copyright (C) 1999-2002 Lauris Kaplinski
 * Copyright (C) 2000-2001 Ximian, Inc.
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include <2geom/forward.h>

#include "sp-shape.h"
#include "svg/svg-length.h"

enum GenericRectType {
    SP_GENERIC_RECT_UNDEFINED, // FIXME shouldn't exist
    SP_GENERIC_RECT,           // Default
    SP_GENERIC_PATH            // LPE
};

class SPRect final : public SPShape {
public:
    SPRect();
    ~SPRect() override;
    int tag() const override { return tag_of<decltype(*this)>; }

    void tag_name_changed(const gchar* oldname, const gchar* newname) override;

    void setPosition(double x, double y, double width, double height);

    /* If SET if FALSE, VALUE is just ignored */
    void setRx(bool set, double value);
    void setRy(bool set, double value);

    double getVisibleRx() const;
    void setVisibleRx(double rx);

    double getVisibleRy() const;
    void setVisibleRy(double ry);

    Geom::Rect getRect() const;

    double getVisibleWidth() const;
    void setVisibleWidth(double rx);

    double getVisibleHeight() const;
    void setVisibleHeight(double ry);

    void compensateRxRy(Geom::Affine xform);
    std::pair<double, double> compensatedRadii(const Geom::Affine& xform) const;
    bool previewCompensatedCorners(const Geom::Affine& xform, Geom::PathVector& replacement) const;
    void applyCompensationPreview(const Geom::Affine& relative, const TransformOptions& options) override;

    void build(SPDocument* doc, Linea::XML::Node* repr) override;

    void set(SPAttr key, const char* value) override;
    void update(SPCtx* ctx, unsigned int flags) override;
    void modified(unsigned int flags) override;
    bool set_rect_path_attribute(Linea::XML::Node* repr);

    Linea::XML::Node* write(Linea::XML::Document* xml_doc, Linea::XML::Node* repr,
                               unsigned int flags) override;
    Linea::Util::NullableString typeName() const override;
    Linea::Util::NullableString displayName() const override;
    void update_patheffect(bool write) override;
    void set_shape() override;
    ItemTransformPlan planTransformEmbedding(const Geom::Affine& transform, const TransformOptions& options) override;
    Geom::Affine applyTransformPlan(const ItemTransformPlan& plan) override;
    bool evaluatePreviewCurve(const ItemTransformPlan& plan, const TransformOptions& options,
                              Geom::PathVector& replacement) const override;

    void snappoints(std::vector<Linea::SnapCandidatePoint>& p,
                    const Linea::SnapPreferences* snapprefs) const override;
    void convert_to_guides() const override;
    GenericRectType type;
    SVGLength x;
    SVGLength y;
    SVGLength width;
    SVGLength height;
    SVGLength rx;
    SVGLength ry;

private:
    static double vectorStretch(Geom::Point p0, Geom::Point p1, Geom::Affine xform);
};

#endif // SEEN_SP_RECT_H
