// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef INKSCAPE_LPE_POWERCLIP_H
#define INKSCAPE_LPE_POWERCLIP_H

/*
 * Inkscape::LPEPowerClip
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "live_effects/effect.h"
#include "live_effects/parameter/message.h"

namespace Inkscape {
namespace LivePathEffect {

class LPEPowerClip : public Effect {
public:
    LPEPowerClip(LivePathEffectObject* lpeobject);
    ~LPEPowerClip() override;
    void doBeforeEffect(const SPLPEItem* lpeitem) override;
    Geom::PathVector doEffect_path(const Geom::PathVector& path_in) override;
    void doOnRemove(const SPLPEItem* /*lpeitem*/) override;
    void doOnVisibilityToggled(const SPLPEItem* lpeitem) override;
    Glib::ustring getId();
    void add();
    void upd();
    void del();
    Geom::PathVector getClipPathvector();

private:
    BoolParam inverse;
    BoolParam flatten;
    BoolParam hide_clip;
    MessageParam message;
    bool _updating;
    bool _legacy;
};

void sp_remove_powerclip(Inkscape::Selection* sel);
void sp_inverse_powerclip(Inkscape::Selection* sel);

} // namespace LivePathEffect
} // namespace Inkscape
#endif
