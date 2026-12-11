// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef INKSCAPE_LPE_ROUGH_HATCHES_H
#define INKSCAPE_LPE_ROUGH_HATCHES_H

/** \file
 * Fills an area with rough hatches.
 */

/*
 * Authors:
 *   JFBarraud
 *
 * Copyright (C) JF Barraud 2008.
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "live_effects/effect.h"
#include "live_effects/parameter/bool.h"
#include "live_effects/parameter/parameter.h"
#include "live_effects/parameter/random.h"
#include "live_effects/parameter/vector.h"

namespace Inkscape {
namespace LivePathEffect {

class LPERoughHatches : public Effect {
public:
    LPERoughHatches(LivePathEffectObject* lpeobject);
    ~LPERoughHatches() override;

    Geom::Piecewise<Geom::D2<Geom::SBasis>>
    doEffect_pwd2(const Geom::Piecewise<Geom::D2<Geom::SBasis>>& pwd2_in) override;

    void doOnApply(const SPLPEItem* lpeitem) override;

    void resetDefaults(const SPItem* item) override;

    void doBeforeEffect(const SPLPEItem* item) override;
    std::vector<PlanNode> getPlan() override;

    std::vector<double> generateLevels(const Geom::Interval& domain, double x_org);

    std::vector<std::vector<Geom::Point>> linearSnake(const Geom::Piecewise<Geom::D2<Geom::SBasis>>& f,
                                                      const Geom::Point& org);

    Geom::Piecewise<Geom::D2<Geom::SBasis>> smoothSnake(const std::vector<std::vector<Geom::Point>>& linearSnake);

private:
    double hatch_dist;
    RandomParam dist_rdm;
    ScalarParam growth;
    // topfront,topback,bottomfront,bottomback handle scales.
    ScalarParam scale_tf, scale_tb, scale_bf, scale_bb;

    RandomParam top_edge_variation;
    RandomParam bot_edge_variation;
    RandomParam top_tgt_variation;
    RandomParam bot_tgt_variation;
    RandomParam top_smth_variation;
    RandomParam bot_smth_variation;

    BoolParam fat_output, do_bend;
    ScalarParam stroke_width_top;
    ScalarParam stroke_width_bot;
    ScalarParam front_thickness, back_thickness;

    VectorParam direction;
    VectorParam bender;

    LPERoughHatches(const LPERoughHatches&) = delete;
    LPERoughHatches& operator = (const LPERoughHatches&) = delete;
};

} // namespace LivePathEffect
} // namespace Inkscape

#endif
