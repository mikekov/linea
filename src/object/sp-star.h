// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef SEEN_SP_STAR_H
#define SEEN_SP_STAR_H

/*
 * <sodipodi:star> implementation
 *
 * Authors:
 *   Mitsuru Oka <oka326@parkcity.ne.jp>
 *   Lauris Kaplinski <lauris@kaplinski.com>
 *
 * Copyright (C) 1999-2002 Lauris Kaplinski
 * Copyright (C) 2000-2001 Ximian, Inc.
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "sp-polygon.h"

enum SPStarPoint { SP_STAR_POINT_KNOT1, SP_STAR_POINT_KNOT2 };

class SPStar final : public SPShape {
public:
    SPStar();
    ~SPStar() override;
    int tag() const override { return tag_of<decltype(*this)>; }

    int sides;

    Geom::Point center;
    double r[2];
    double arg[2];
    bool flatsided;

    double rounded;
    double randomized;

    void build(SPDocument* document, Linea::XML::Node* repr) override;
    Linea::XML::Node* write(Linea::XML::Document* xml_doc, Linea::XML::Node* repr,
                               unsigned int flags) override;
    void set(SPAttr key, const char* value) override;
    void update(SPCtx* ctx, unsigned int flags) override;

    Linea::Util::NullableString typeName() const override;
    Linea::Util::NullableString displayName() const override;
    char* description() const override;
    void snappoints(std::vector<Linea::SnapCandidatePoint>& p,
                    const Linea::SnapPreferences* snapprefs) const override;
    void update_patheffect(bool write) override;
    void set_shape() override;
    ItemTransformPlan planTransformEmbedding(const Geom::Affine& transform, const TransformOptions& options) override;
    Geom::Affine applyTransformPlan(const ItemTransformPlan& plan) override;
    double getSideLength() const;
    void setSideLength(double length);
    void turn_upright();
};

void sp_star_position_set(SPStar* star, int sides, Geom::Point center, double r1, double r2, double arg1, double arg2,
                          bool isflat, double rounded, double randomized);
void sp_star_set_regular_polygon(SPStar* star, int sides, Geom::Point center, double side_length);

Geom::Point sp_star_get_xy(const SPStar* star, SPStarPoint point, int index, bool randomized = false);

#endif
