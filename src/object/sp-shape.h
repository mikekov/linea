// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef SEEN_SP_SHAPE_H
#define SEEN_SP_SHAPE_H

/*
 * Authors:
 *   Lauris Kaplinski <lauris@kaplinski.com>
 *   Abhishek Sharma
 *   Jon A. Cruz <jon@joncruz.org>
 *   Johan Engelen
 *
 * Copyright (C) 1999-2002 Lauris Kaplinski
 * Copyright (C) 2000-2001 Ximian, Inc.
 * Copyright (C) 1999-2012 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include <cstddef>
#include <memory>
#include <sigc++/connection.h>
#include <2geom/forward.h>
#include <2geom/pathvector.h>

#include "sp-lpe-item.h"
#include "sp-marker-loc.h"

#define SP_SHAPE_WRITE_PATH (1 << 2)

class SPDesktop;
class SPMarker;
struct ItemTransformPlan;
struct TransformOptions;
namespace Inkscape {
class DrawingItem;
}

/**
 * Base class for shapes, including <path> element
 */
class SPShape : public SPLPEItem {
public:
    SPShape();
    ~SPShape() override;
    int tag() const override { return tag_of<decltype(*this)>; }

    const Geom::PathVector* curve() const;
    std::shared_ptr<const Geom::PathVector> sharedCurve() const { return _curve; }
    /**
     * Evaluate the curve the item would have if the transform plan were committed,
     * expressed in the item's coordinates.
     * @return false when the existing curve plus the plan's affine is sufficient.
     */
    virtual bool evaluatePreviewCurve(const ItemTransformPlan& plan, const TransformOptions& options,
                                      Geom::PathVector& replacement) const;
    void applyCompensationPreview(const Geom::Affine& relative, const TransformOptions& options) override;
    /**
     * Position marker instances for an evaluated curve during a transform preview.
     */
    void previewMarkers(Inkscape::DrawingItem& view, const Geom::PathVector& curve,
                        double stroke_width);
    /** Restore marker instances to reflect the item's unchanged curve. */
    void restoreMarkers(Inkscape::DrawingItem& view);
    const Geom::PathVector* curveBeforeLPE() const;
    const Geom::PathVector* curveForEdit() const;

public:
    void setCurve(const Geom::PathVector*);
    void setCurve(Geom::PathVector);
    void setCurveInsync(const Geom::PathVector*);
    void setCurveInsync(Geom::PathVector);
    void setCurveBeforeLPE(const Geom::PathVector*);
    void setCurveBeforeLPE(Geom::PathVector);
    bool checkBrokenPathEffect();
    bool prepareShapeForLPE(Geom::PathVector&& c);
    int hasMarkers() const;
    int numberOfMarkers(int type) const;

    // bbox cache
    mutable bool bbox_geom_cache_is_valid = false;
    mutable bool bbox_vis_cache_is_valid = false;
    mutable Geom::Affine bbox_geom_cache_transform;
    mutable Geom::Affine bbox_vis_cache_transform;
    mutable Geom::OptRect bbox_geom_cache;
    mutable Geom::OptRect bbox_vis_cache;

protected:
    bool canEmbedTransform(const TransformOptions& options) override {
        return !pathEffectsEnabled() || optimizeTransforms(options);
    }
    std::optional<Geom::PathVector> _curve_before_lpe;
    std::shared_ptr<const Geom::PathVector> _curve;

public:
    SPMarker* _marker[SP_MARKER_LOC_QTY];
    sigc::connection _release_connect[SP_MARKER_LOC_QTY];
    sigc::connection _modified_connect[SP_MARKER_LOC_QTY];

    void build(SPDocument* document, Inkscape::XML::Node* repr) override;
    void release() override;
    void update(SPCtx* ctx, unsigned int flags) override;
    void modified(unsigned int flags) override;

    void set(SPAttr key, const char* value) override;
    Inkscape::XML::Node* write(Inkscape::XML::Document* xml_doc, Inkscape::XML::Node* repr,
                               unsigned int flags) override;

    Geom::OptRect bbox(const Geom::Affine& transform, SPItem::BBoxType bboxtype) const override;
    Geom::OptRect either_bbox(const Geom::Affine& transform, SPItem::BBoxType bboxtype, bool cache_is_valid,
                              const Geom::OptRect& bbox_cache, const Geom::Affine& transform_cache) const;
    void print(SPPrintContext* ctx) override;
    std::optional<Geom::PathVector> documentExactBounds() const override;

    Inkscape::DrawingItem* show(Inkscape::Drawing& drawing, unsigned int key, unsigned int flags) override;
    void hide(unsigned int key) override;

    void snappoints(std::vector<Inkscape::SnapCandidatePoint>& p,
                    const Inkscape::SnapPreferences* snapprefs) const override;

    virtual void set_shape();
    void update_patheffect(bool write) override;

    void set_marker(unsigned key, const char* value);
    std::vector<std::tuple<SPMarkerLoc, SPMarker*, Geom::Affine>> get_markers() const;
    std::vector<std::tuple<SPMarkerLoc, SPMarker*, Geom::Affine>>
    get_markers(const Geom::PathVector& pathv, double stroke_width) const;
};

Geom::Affine sp_shape_marker_get_transform(const Geom::Curve& c1, const Geom::Curve& c2);
Geom::Affine sp_shape_marker_get_transform_at_start(const Geom::Curve& c);
Geom::Affine sp_shape_marker_get_transform_at_end(const Geom::Curve& c);

#endif // SEEN_SP_SHAPE_H
