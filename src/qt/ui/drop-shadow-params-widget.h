// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * DropShadowParamsWidget — parameters UI for a Drop Shadow filter section.
 *
 * Shadow type, color, blur radius and x/y offset controls; layout lives in
 * drop-shadow-params-widget.ui. The widget tracks a complete DropShadowParams
 * value and emits it whole on any control change, matching
 * modify_filter_drop_shadow's rewrite-everything contract.
 */

#ifndef LINEA_UI_DROP_SHADOW_PARAMS_WIDGET_H
#define LINEA_UI_DROP_SHADOW_PARAMS_WIDGET_H

#include <QWidget>
#include <memory>

#include "util/filter-shadow.h"

class SPDesktop;

namespace Ui {
class DropShadowParamsWidget;
}

namespace Linea::UI {

class DropShadowParamsWidget : public QWidget {
    Q_OBJECT

public:
    explicit DropShadowParamsWidget(QWidget* parent = nullptr);
    ~DropShadowParamsWidget() override;

    /// The color picker needs the desktop for its popup panel.
    void setDesktop(SPDesktop* desktop);

    /// Sync all controls from the given parameters. Does not emit
    /// paramsChanged.
    void setParams(const Linea::FilterShadow::DropShadowParams& params);
    const Linea::FilterShadow::DropShadowParams& params() const { return _params; }

Q_SIGNALS:
    void paramsChanged(const Linea::FilterShadow::DropShadowParams& params);

private:
    void updateParams(std::function<void(Linea::FilterShadow::DropShadowParams&)> mutate);

    std::unique_ptr<Ui::DropShadowParamsWidget> _ui;
    Linea::FilterShadow::DropShadowParams _params;
};

} // namespace Linea::UI

#endif // LINEA_UI_DROP_SHADOW_PARAMS_WIDGET_H
