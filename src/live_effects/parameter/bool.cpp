// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Copyright (C) Johan Engelen 2007 <j.b.c.engelen@utwente.nl>
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "bool.h"

#include <glibmm/i18n.h>

#include <QCheckBox>
#include <QHBoxLayout>
#include <QMouseEvent>

#include "live_effects/effect.h"
#include "qt/ui/eliding-label.h"
#include "util/numeric/converters.h"


namespace Inkscape {

namespace LivePathEffect {

namespace {

class BoolParamLabel : public Linea::UI::ElidingLabel {
public:
    explicit BoolParamLabel(QCheckBox* checkbox) : _checkbox(checkbox) {}

protected:
    void mousePressEvent(QMouseEvent* event) override {
        if (event->button() != Qt::LeftButton || !_checkbox->isEnabled()) {
            Linea::UI::ElidingLabel::mousePressEvent(event);
            return;
        }
        _pressed = true;
        event->accept();
    }

    void mouseReleaseEvent(QMouseEvent* event) override {
        if (event->button() != Qt::LeftButton || !_pressed) {
            Linea::UI::ElidingLabel::mouseReleaseEvent(event);
            return;
        }
        _pressed = false;
        event->accept();
        if (rect().contains(event->position().toPoint())) {
            _checkbox->click();
        }
    }

private:
    QCheckBox* _checkbox;
    bool _pressed = false;
};

}

BoolParam::BoolParam( const Glib::ustring& label, const Glib::ustring& tip,
                      const Glib::ustring& key, Inkscape::UI::Widget::Registry* wr,
                      Effect* effect, bool default_value)
    : Parameter(label, tip, key, wr, effect), value(default_value), defvalue(default_value)
{
}

BoolParam::~BoolParam() = default;

void
BoolParam::param_set_default()
{
    param_setValue(defvalue);
}

void 
BoolParam::param_update_default(bool const default_value)
{
    defvalue = default_value;
}

void 
BoolParam::param_update_default(const gchar * default_value)
{
    param_update_default(Inkscape::Util::read_bool(default_value, defvalue));
}

bool
BoolParam::param_readSVGValue(const gchar * strvalue)
{
    param_setValue(Inkscape::Util::read_bool(strvalue, defvalue));
    return true; // not correct: if value is unacceptable, should return false!
}

Glib::ustring
BoolParam::param_getSVGValue() const
{
    return value ? "true" : "false";
}

Glib::ustring
BoolParam::param_getDefaultSVGValue() const
{
    return defvalue ? "true" : "false";
}

QWidget*
BoolParam::param_newWidget()
{
    if (!widget_is_visible) return nullptr;

    auto container = new QWidget();
    auto layout = new QHBoxLayout(container);
    layout->setContentsMargins(0, 0, 0, 0);

    // Text lives in a separate fading label: a QCheckBox's minimumSizeHint
    // includes its full text width, which would pin the grid column's minimum.
    auto checkbox = new QCheckBox();
    checkbox->setChecked(value);
    layout->addWidget(checkbox);

    auto label = new BoolParamLabel(checkbox);
    label->setBuddy(checkbox);
    label->setFullText(normalize_label_text(param_label));
    label->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    label->setMinimumWidth(0);
    layout->addWidget(label, 1);

    QObject::connect(checkbox, &QCheckBox::toggled, [this](bool v) {
        param_setValue(v);
        param_write_to_repr(value ? "true" : "false");
    });

    return container;
}

void
BoolParam::param_setValue(bool newvalue)
{
    if (value != newvalue) {
        param_effect->refresh_widgets = true;
    }
    value = newvalue;
}

} /* namespace LivePathEffect */

} /* namespace Inkscape */
