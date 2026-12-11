// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef INKSCAPE_LPE_SPIRO_H
#define INKSCAPE_LPE_SPIRO_H

/*
 * Inkscape::LPESpiro
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "live_effects/effect.h"
#include "live_effects/parameter/message.h"

namespace Inkscape {
namespace LivePathEffect {

class LPESpiro : public Effect {
public:
    LPESpiro(LivePathEffectObject* lpeobject);
    ~LPESpiro() override;
    LPESpiro(const LPESpiro&) = delete;
    LPESpiro& operator = (const LPESpiro&) = delete;

    LPEPathFlashType pathFlashType() const override { return SUPPRESS_FLASH; }

    void doEffect(Geom::PathVector& curve) override;
    std::vector<PlanNode> getPlan() override;

private:
    MessageParam _info;
};

void sp_spiro_do_effect(Geom::PathVector& curve);

} // namespace LivePathEffect
} // namespace Inkscape

#endif
