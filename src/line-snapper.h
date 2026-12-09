// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef SEEN_LINE_SNAPPER_H
#define SEEN_LINE_SNAPPER_H
/*
 *    Authors:
 *      Carl Hetherington <inkscape@carlh.net>
 *      Diederik van Lierop <mail@diedenrezi.nl>
 *
 * 	  Copyright (C) 1999-2008 Authors
 *
 *    Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include <functional>
#include <utility>

#include "snapper.h"

namespace Inkscape {

class SnapCandidatePoint;

/**
 * Superclass for snappers to horizontal and vertical lines.
 */
class LineSnapper : public Snapper {
public:
    LineSnapper(SnapManager* sm, const Geom::Coord d);

    void freeSnap(IntermSnapResults& isr, const Inkscape::SnapCandidatePoint& p, const Geom::OptRect& bbox_to_snap,
                  const std::vector<const SPObject*>* it,
                  std::vector<Inkscape::SnapCandidatePoint>* unselected_nodes) const override;

    void constrainedSnap(IntermSnapResults& isr, const Inkscape::SnapCandidatePoint& p,
                         const Geom::OptRect& bbox_to_snap, const SnapConstraint& c,
                         const std::vector<const SPObject*>* it,
                         std::vector<SnapCandidatePoint>* unselected_nodes) const override;

protected:
    struct SnapLine {
        Geom::Point first;
        Geom::Point second;
        std::function<bool(const Geom::Point&)> validity;
        SnapLine(Geom::Point normal, Geom::Point origin, std::function<bool(const Geom::Point&)> valid = {})
            : first(normal)
            , second(origin)
            , validity(std::move(valid)) {}
    };
    using LineList = std::list<SnapLine>;
    // first point is a vector normal to the line
    // second point is a point on the line

private:
    /**
     *  \param p Point that we are trying to snap.
     *  \return List of lines that we should try snapping to.
     */
    virtual LineList _getSnapLines(const Geom::Point& p) const = 0;

    virtual SnappedLine& _addSnappedLine(IntermSnapResults& isr, const Geom::Point& snapped_point,
                                         const Geom::Coord& snapped_distance, const SnapSourceType& source,
                                         long source_num, const Geom::Point& normal_to_line,
                                         const Geom::Point& point_on_line) const = 0;

    // Will only be implemented for guide lines, because grid lines don't have an origin
    virtual void _addSnappedLinesOrigin(IntermSnapResults& isr, const Geom::Point& origin,
                                        const Geom::Coord& snapped_distance, const SnapSourceType& source,
                                        long source_num, bool constrained_snap) const;

    virtual void _addSnappedLinePerpendicularly(IntermSnapResults& isr, const Geom::Point& snapped_point,
                                                const Geom::Coord& snapped_distance, const SnapSourceType& source,
                                                long source_num, bool constrained_snap) const = 0;
    virtual void _addSnappedPoint(IntermSnapResults& isr, const Geom::Point& snapped_point,
                                  const Geom::Coord& snapped_distance, const SnapSourceType& source, long source_num,
                                  bool constrained_snap) const = 0;
};

} // namespace Inkscape

#endif /* !SEEN_LINE_SNAPPER_H */
