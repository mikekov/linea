// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef LINEA_LPE_GEARS_H
#define LINEA_LPE_GEARS_H

/*
 * Linea::LPEGears
 *
 * Copyright (C) Johan Engelen 2007 <j.b.c.engelen@utwente.nl>
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 *
 *
 */

#include "live_effects/effect.h"
#include "live_effects/parameter/parameter.h"

namespace Linea {
namespace LivePathEffect {

class LPEGears : public Effect {
public:
    LPEGears(LivePathEffectObject* lpeobject);
    ~LPEGears() override;

    Geom::PathVector doEffect_path(const Geom::PathVector& path_in) override;

private:
    ScalarParam teeth;
    ScalarParam phi;
    ScalarParam min_radius;

    LPEGears(const LPEGears&) = delete;
    LPEGears& operator = (const LPEGears&) = delete;
};

}; // namespace LivePathEffect
}; // namespace Linea

#endif
