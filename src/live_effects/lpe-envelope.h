// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef INKSCAPE_LPE_ENVELOPE_H
#define INKSCAPE_LPE_ENVELOPE_H

/*
 * Inkscape::LPEEnvelope
 *
 * Copyright (C) Steren Giannini 2008 <steren.giannini@gmail.com>
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include <2geom/bezier-to-sbasis.h>
#include <2geom/d2.h>
#include <2geom/piecewise.h>
#include <2geom/sbasis-geometric.h>
#include <2geom/sbasis-to-bezier.h>
#include <2geom/sbasis.h>

#include "live_effects/effect.h"
#include "live_effects/lpegroupbbox.h"
#include "live_effects/parameter/bool.h"
#include "live_effects/parameter/enum.h"
#include "live_effects/parameter/path.h"

namespace Inkscape {
namespace LivePathEffect {

class LPEEnvelope
    : public Effect
    , GroupBBoxEffect {
public:
    LPEEnvelope(LivePathEffectObject* lpeobject);
    ~LPEEnvelope() override;

    bool doOnOpen(const SPLPEItem* lpeitem) override;
    void doBeforeEffect(const SPLPEItem* lpeitem) override;
    void transform_multiply(const Geom::Affine& postmul, bool set) override;

    Geom::Piecewise<Geom::D2<Geom::SBasis>>
    doEffect_pwd2(const Geom::Piecewise<Geom::D2<Geom::SBasis>>& pwd2_in) override;

    void resetDefaults(const SPItem* item) override;

private:
    PathParam bend_path1;
    PathParam bend_path2;
    PathParam bend_path3;
    PathParam bend_path4;
    BoolParam xx;
    BoolParam yy;

    void on_pattern_pasted();

    LPEEnvelope(const LPEEnvelope&);
    LPEEnvelope& operator = (const LPEEnvelope&);
};

}; // namespace LivePathEffect
}; // namespace Inkscape

#endif
