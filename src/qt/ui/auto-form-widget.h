// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * AutoFormWidget — generates its controls from a declarative FieldSpec list.
 * The caller needs to bridge values to and from its own data.
 */

#ifndef LINEA_UI_AUTO_FORM_WIDGET_H
#define LINEA_UI_AUTO_FORM_WIDGET_H

#include <QWidget>
#include <cstddef>
#include <memory>
#include <span>
#include <vector>

#include "util/auto-form.h"

class SPDesktop;

namespace Ui {
class AutoFormWidget;
}

namespace Linea::UI {

class AutoFormWidget : public QWidget {
    Q_OBJECT

public:
    explicit AutoFormWidget(
        std::span<const AutoForm::FieldSpec> specs, QWidget* parent = nullptr);
    ~AutoFormWidget() override;

    /// Some generated controls (e.g. color picker) will use the desktop if provided.
    void setDesktop(SPDesktop* desktop);

    /// Push a full values snapshot into the controls. Does not emit valueChanged.
    void setValues(const AutoForm::FieldValues& values);

Q_SIGNALS:
    void valueChanged(const AutoForm::FieldSpec& spec, const AutoForm::FieldValue& value);

private:
    void build();
    /// Store one control's value, re-evaluate conditions, emit valueChanged.
    void updateValue(size_t index, const AutoForm::FieldValue& value);
    /// Apply enabledIf/visibleIf to all controls from the current _values.
    void reevaluateConditions();

    const std::span<const AutoForm::FieldSpec> _specs;
    std::unique_ptr<Ui::AutoFormWidget> _ui;

    SPDesktop* _desktop = nullptr;
    std::vector<QWidget*> _controls;       // parallel to _specs
    std::vector<int> _enabledOn, _visibleOn; // resolved condition targets, -1 = none
    AutoForm::FieldValues _values;         // current control values
};

} // namespace Linea::UI

#endif // LINEA_UI_AUTO_FORM_WIDGET_H
