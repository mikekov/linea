// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef LINEA_LPE_BOUNDING_BOX_H
#define LINEA_LPE_BOUNDING_BOX_H

/*
 * Linea::LPEFillBetweenStrokes
 *
 * Copyright (C) Theodore Janeczko 2012 <flutterguy317@gmail.com>
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "live_effects/effect.h"
#include "live_effects/parameter/originalsatellite.h"

namespace Linea {
namespace LivePathEffect {

class LPEBoundingBox : public Effect {
public:
    LPEBoundingBox(LivePathEffectObject* lpeobject);
    ~LPEBoundingBox() override;
    void doBeforeEffect(const SPLPEItem* lpeitem) override;
    bool doOnOpen(const SPLPEItem* lpeitem) override;
    void doEffect(Geom::PathVector& curve) override;
    void doOnApply(const SPLPEItem* lpeitem) override;

private:
    OriginalSatelliteParam linked_path;
    BoolParam visual_bounds;

private:
    LPEBoundingBox(const LPEBoundingBox&) = delete;
    LPEBoundingBox& operator = (const LPEBoundingBox&) = delete;
};

}; // namespace LivePathEffect
}; // namespace Linea

#endif
