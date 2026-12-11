// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * @brief Taper Stroke path effect (meant as a replacement for using Power Strokes for tapering)
 */
/* Authors:
 *   Liam P White <inkscapebrony@gmail.com>
 * Copyright (C) 2014 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef INKSCAPE_LPE_TAPERSTROKE_H
#define INKSCAPE_LPE_TAPERSTROKE_H

#include "live_effects/effect.h"
#include "live_effects/parameter/enum.h"
#include "live_effects/parameter/enumarray.h"
#include "live_effects/parameter/parameter.h"
#include "live_effects/parameter/scalararray.h"

namespace Inkscape {
namespace LivePathEffect {

namespace TpS {
// we need a separate namespace to avoid clashes with other LPEs
class KnotHolderEntityAttachBegin;
class KnotHolderEntityAttachEnd;
} // namespace TpS

class LPETaperStroke : public Effect {
public:
    LPETaperStroke(LivePathEffectObject* lpeobject);
    ~LPETaperStroke() override;

    void doOnApply(const SPLPEItem* lpeitem) override;
    void doOnRemove(const SPLPEItem* lpeitem) override;
    void doBeforeEffect(const SPLPEItem* lpeitem) override;
    Geom::PathVector doEffect_path(const Geom::PathVector& path_in) override;
    Geom::PathVector doEffect_simplePath(const Geom::Path& path, size_t index, double start, double end);
    void transform_multiply(const Geom::Affine& postmul, bool set) override;

    void addKnotHolderEntities(KnotHolder* knotholder, SPItem* item) override;
    std::vector<PlanNode> getPlan() override;

protected:
    friend class TpS::KnotHolderEntityAttachBegin;
    friend class TpS::KnotHolderEntityAttachEnd;
    ScalarArrayParam attach_start;
    ScalarArrayParam attach_end;
    ScalarArrayParam start_smoothing;
    ScalarArrayParam end_smoothing;

private:
    ScalarParam subpath;
    ScalarParam line_width;
    EnumParam<unsigned> join_type;
    EnumArrayParam start_shape;
    EnumArrayParam end_shape;
    ScalarParam miter_limit;
    size_t previous_size = 1;
    std::vector<Geom::Point> start_attach_point;
    std::vector<Geom::Point> end_attach_point;
    size_t prev_subpath = Glib::ustring::npos;
    Geom::PathVector pathv_out;
    LPETaperStroke(const LPETaperStroke&) = delete;
    LPETaperStroke& operator = (const LPETaperStroke&) = delete;
};

} // namespace LivePathEffect
} // namespace Inkscape

#endif
