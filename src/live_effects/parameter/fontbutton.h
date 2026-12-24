// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef LINEA_LIVEPATHEFFECT_PARAMETER_FONT_H
#define LINEA_LIVEPATHEFFECT_PARAMETER_FONT_H

/*
 * Linea::LivePathEffectParameters
 *
 * Authors:
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */
#include <glib.h>

#include "live_effects/parameter/parameter.h"

namespace Linea {

namespace LivePathEffect {

class FontButtonParam : public Parameter {
public:
    FontButtonParam(const Glib::ustring& label, const Glib::ustring& tip, const Glib::ustring& key,
                    Linea::UI::Widget::Registry* wr, Effect* effect, const Glib::ustring default_value = "Sans 10");
    ~FontButtonParam() override = default;

    QWidget* param_newWidget() override;
    bool param_readSVGValue(const gchar* strvalue) override;
    void param_update_default(const gchar* default_value) override;
    Glib::ustring param_getSVGValue() const override;
    Glib::ustring param_getDefaultSVGValue() const override;

    void param_setValue(Glib::ustring newvalue);

    void param_set_default() override;

    const Glib::ustring get_value() const { return defvalue; };
    ParamType paramType() const override { return ParamType::FONT_BUTTON; };

private:
    FontButtonParam(const FontButtonParam&) = delete;
    FontButtonParam& operator = (const FontButtonParam&) = delete;
    Glib::ustring value;
    Glib::ustring defvalue;
};

} // namespace LivePathEffect

} // namespace Linea

#endif
