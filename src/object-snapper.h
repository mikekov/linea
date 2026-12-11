// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef SEEN_OBJECT_SNAPPER_H
#define SEEN_OBJECT_SNAPPER_H
/*
 * Authors:
 *   Carl Hetherington <inkscape@carlh.net>
 *   Diederik van Lierop <mail@diedenrezi.nl>
 *
 * Copyright (C) 2005 - 2011 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include <memory>

#include "snap-candidate.h"
#include "snapper.h"

class SPDesktop;
class SPNamedView;
class SPObject;
class SPPath;
class SPDesktop;

namespace Inkscape {

/**
 * Snapping things to objects.
 */
class ObjectSnapper : public Snapper {
public:
    ObjectSnapper(SnapManager* sm, const Geom::Coord d);
    ~ObjectSnapper() override;

    /**
     * @return true if this Snapper will snap at least one kind of point.
     */
    bool ThisSnapperMightSnap() const override;

    /**
     * @return Snap tolerance (desktop coordinates); depends on current zoom so that it's always the same in screen
     * pixels.
     */
    Geom::Coord getSnapperTolerance() const override; // returns the tolerance of the snapper in screen pixels (i.e.
                                                      // independent of zoom)

    bool getSnapperAlwaysSnap(const SnapSourceType& source) const override; // if true, then the snapper will always
                                                                            // snap, regardless of its tolerance

    void freeSnap(IntermSnapResults& isr, const Inkscape::SnapCandidatePoint& p, const Geom::OptRect& bbox_to_snap,
                  const std::vector<const SPObject*>* it,
                  std::vector<SnapCandidatePoint>* unselected_nodes) const override;

    void constrainedSnap(IntermSnapResults& isr, const Inkscape::SnapCandidatePoint& p,
                         const Geom::OptRect& bbox_to_snap, const SnapConstraint& c,
                         const std::vector<const SPObject*>* it,
                         std::vector<SnapCandidatePoint>* unselected_nodes) const override;

private:
    std::unique_ptr<std::vector<SnapCandidatePoint>> _points_to_snap_to;
    std::unique_ptr<std::vector<SnapCandidatePath>> _paths_to_snap_to;

    void _snapNodes(IntermSnapResults& isr,
                    const Inkscape::SnapCandidatePoint& p, // in desktop coordinates
                    std::vector<SnapCandidatePoint>* unselected_nodes, const SnapConstraint& c = SnapConstraint(),
                    const Geom::Point& p_proj_on_constraint = Geom::Point()) const;

    void _snapTranslatingGuide(IntermSnapResults& isr, const Geom::Point& p, const Geom::Point& guide_normal) const;

    void _collectNodes(const Inkscape::SnapSourceType& t, const bool& first_point) const;

    void _snapPaths(IntermSnapResults& isr,
                    const Inkscape::SnapCandidatePoint& p,                       // in desktop coordinates
                    std::vector<Inkscape::SnapCandidatePoint>* unselected_nodes, // in desktop coordinates
                    const SPPath* selected_path) const;

    void _snapPathsConstrained(IntermSnapResults& isr,
                               const Inkscape::SnapCandidatePoint& p, // in desktop coordinates
                               const SnapConstraint& c, const Geom::Point& p_proj_on_constraint,
                               std::vector<SnapCandidatePoint>* unselected_nodes, const SPPath* selected_path) const;

    void _snapPathsTangPerp(bool snap_tang, bool snap_perp, IntermSnapResults& isr, const SnapCandidatePoint& p,
                            const Geom::Curve* curve, const SPDesktop* dt) const;

    bool isUnselectedNode(const Geom::Point& point,
                          const std::vector<Inkscape::SnapCandidatePoint>* unselected_nodes) const;

    /**
     * Returns index of first NR_END bpath in array.
     */
    void _collectPaths(Geom::Point p, const Inkscape::SnapSourceType source_type, const bool& first_point) const;

    void _clear_paths() const;
    Geom::PathVector _getBorderPathv() const;
    Geom::PathVector _getPathvFromRect(const Geom::Rect rect) const;
    bool _allowSourceToSnapToTarget(SnapSourceType source, SnapTargetType target, bool strict_snapping) const;

}; // end of ObjectSnapper class

void getBBoxPoints(const Geom::OptRect bbox, std::vector<SnapCandidatePoint>* points, const bool isTarget,
                   const bool corners, const bool edges, const bool midpoint);
void getBBoxPoints(const Geom::OptRect bbox, std::vector<SnapCandidatePoint>* points, const bool isTarget,
                   Inkscape::SnapSourceType corners, Inkscape::SnapTargetType cornert, Inkscape::SnapSourceType edges,
                   Inkscape::SnapTargetType edget, Inkscape::SnapSourceType midpoints,
                   Inkscape::SnapTargetType midpointt);

} // end of namespace Inkscape

#endif
