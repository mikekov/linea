// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef INKSCAPE_LPE_TEXT_LABEL_H
#define INKSCAPE_LPE_TEXT_LABEL_H

/** \file
 * LPE <text_label> implementation
 */
/*
 * Authors:
 *   Maximilian Albert
 *   Johan Engelen
 *
 * Copyright (C) Maximilian Albert 2008 <maximilian.albert@gmail.com>
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "live_effects/effect.h"
#include "live_effects/parameter/text.h"

namespace Inkscape {
namespace LivePathEffect {

class LPETextLabel : public Effect {
public:
    LPETextLabel(LivePathEffectObject* lpeobject);
    ~LPETextLabel() override;

    Geom::Piecewise<Geom::D2<Geom::SBasis>>
    doEffect_pwd2(const Geom::Piecewise<Geom::D2<Geom::SBasis>>& pwd2_in) override;

private:
    TextParam label;

    LPETextLabel(const LPETextLabel&) = delete;
    LPETextLabel& operator = (const LPETextLabel&) = delete;
};

} // namespace LivePathEffect
} // namespace Inkscape

#endif
