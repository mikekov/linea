// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef LINEA_LPE_SIMPLIFY_H
#define LINEA_LPE_SIMPLIFY_H

/*
 * Linea::LPESimplify
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */
#include "live_effects/effect.h"
#include "live_effects/lpegroupbbox.h"
#include "live_effects/parameter/bool.h"
#include "live_effects/parameter/togglebutton.h"

namespace Linea {
namespace LivePathEffect {

class LPESimplify
    : public Effect
    , GroupBBoxEffect {
public:
    LPESimplify(LivePathEffectObject* lpeobject);
    ~LPESimplify() override;
    LPESimplify(const LPESimplify&) = delete;
    LPESimplify& operator = (const LPESimplify&) = delete;

    void doEffect(Geom::PathVector& curve) override;

    void doBeforeEffect(const SPLPEItem* lpeitem) override;

    virtual void generateHelperPathAndSmooth(Geom::PathVector& result);

    void doOnApply(const SPLPEItem* lpeitem) override;

    virtual void drawNode(Geom::Point p);

    virtual void drawHandle(Geom::Point p);

    virtual void drawHandleLine(Geom::Point p, Geom::Point p2);
    ScalarParam threshold;

protected:
    void addCanvasIndicators(const SPLPEItem* /*lpeitem*/, std::vector<Geom::PathVector>& hp_vec) override;

private:
    void setVersioningData();
    ScalarParam steps;
    ScalarParam smooth_angles;
    ScalarParam helper_size;
    BoolParam simplify_individual_paths;
    ToggleButtonParam simplify_just_coalesce;

    double radius_helper_nodes;
    Geom::PathVector hp;
    Geom::OptRect bbox;
};

}; // namespace LivePathEffect
}; // namespace Linea
#endif
