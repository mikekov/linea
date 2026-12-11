// SPDX-License-Identifier: GPL-2.0-or-later
/*
 *  Snapping things to guides.
 *
 * Authors:
 *   Lauris Kaplinski <lauris@kaplinski.com>
 *   Frank Felfe <innerspace@iname.com>
 *   Carl Hetherington <inkscape@carlh.net>
 *
 * Copyright (C) 1999-2002 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "desktop.h"
#include "object/sp-guide.h"
#include "object/sp-namedview.h"
#include "preferences.h"

Inkscape::GuideSnapper::GuideSnapper(SnapManager* sm, const Geom::Coord d)
    : LineSnapper(sm, d) {}

/**
 *  \return Snap tolerance (desktop coordinates); depends on current zoom so that it's always the same in screen pixels
 */
Geom::Coord Inkscape::GuideSnapper::getSnapperTolerance() const {
    return _snapmanager->getSnapperTolerance(_snapmanager->snapprefs.getGuideTolerance());
}

bool Inkscape::GuideSnapper::getSnapperAlwaysSnap(const SnapSourceType& source) const {
    if (source == SNAPSOURCE_GUIDE || source == SNAPSOURCE_GUIDE_ORIGIN)
        return false; // Don't always snap to other guides
    return Preferences::get()->getBool("/options/snap/guide/always", false);
}

Inkscape::GuideSnapper::LineList Inkscape::GuideSnapper::_getSnapLines(const Geom::Point& /*p*/) const {
    LineList s;

    if (nullptr == _snapmanager->getNamedView() || ThisSnapperMightSnap() == false) {
        return s;
    }

    const SPGuide* guide_to_ignore = _snapmanager->getGuideToIgnore();
    std::vector<SPGuide*> guides = _snapmanager->getNamedView()->guides;
    for (auto guide : guides) {
        if (guide != guide_to_ignore) {
            s.emplace_back(guide->getNormal(), guide->getPoint());
        }
    }

    return s;
}

/**
 *  \return true if this Snapper will snap at least one kind of point.
 */
bool Inkscape::GuideSnapper::ThisSnapperMightSnap() const {
    if (_snapmanager->getNamedView() == nullptr) {
        return false;
    }

    return (_snap_enabled && _snapmanager->snapprefs.isTargetSnappable(Inkscape::SNAPTARGET_GUIDE) &&
            _snapmanager->getNamedView()->showguides);
}

Inkscape::SnappedLine& Inkscape::GuideSnapper::_addSnappedLine(IntermSnapResults& isr, const Geom::Point& snapped_point,
                                                               const Geom::Coord& snapped_distance,
                                                               const SnapSourceType& source, long source_num,
                                                               const Geom::Point& normal_to_line,
                                                               const Geom::Point& point_on_line) const {
    SnappedLine dummy = SnappedLine(snapped_point, snapped_distance, source, source_num, Inkscape::SNAPTARGET_GUIDE,
                                    getSnapperTolerance(), getSnapperAlwaysSnap(source), normal_to_line, point_on_line);
    isr.guide_lines.push_back(dummy);
    return isr.guide_lines.back();
}

void Inkscape::GuideSnapper::_addSnappedLinesOrigin(IntermSnapResults& isr, const Geom::Point& origin,
                                                    const Geom::Coord& snapped_distance, const SnapSourceType& source,
                                                    long source_num, bool constrained_snap) const {
    SnappedPoint dummy = SnappedPoint(origin, source, source_num, Inkscape::SNAPTARGET_GUIDE_ORIGIN, snapped_distance,
                                      getSnapperTolerance(), getSnapperAlwaysSnap(source), constrained_snap, true);
    isr.points.push_back(dummy);
}

void Inkscape::GuideSnapper::_addSnappedLinePerpendicularly(IntermSnapResults& isr, const Geom::Point& snapped_point,
                                                            const Geom::Coord& snapped_distance,
                                                            const SnapSourceType& source, long source_num,
                                                            bool constrained_snap) const {
    SnappedPoint dummy =
        SnappedPoint(snapped_point, source, source_num, Inkscape::SNAPTARGET_GUIDE_PERPENDICULAR, snapped_distance,
                     getSnapperTolerance(), getSnapperAlwaysSnap(source), constrained_snap, true);
    isr.points.push_back(dummy);
}

void Inkscape::GuideSnapper::_addSnappedPoint(IntermSnapResults& isr, const Geom::Point& snapped_point,
                                              const Geom::Coord& snapped_distance, const SnapSourceType& source,
                                              long source_num, bool constrained_snap) const {
    SnappedPoint dummy = SnappedPoint(snapped_point, source, source_num, Inkscape::SNAPTARGET_GUIDE, snapped_distance,
                                      getSnapperTolerance(), getSnapperAlwaysSnap(source), constrained_snap, true);
    isr.points.push_back(dummy);
}
