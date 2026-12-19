// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * BlurParamsWidget — parameters UI for a Gaussian blur filter section.
 *
 * A percentage SpinScale driving the blur amount; layout lives in
 * blur-params-widget.ui.
 */

#ifndef LINEA_UI_BLUR_PARAMS_WIDGET_H
#define LINEA_UI_BLUR_PARAMS_WIDGET_H

#include <QWidget>
#include <memory>

namespace Ui {
class BlurParamsWidget;
}

namespace Linea::UI {

class BlurParamsWidget : public QWidget {
    Q_OBJECT

public:
    explicit BlurParamsWidget(QWidget* parent = nullptr);
    ~BlurParamsWidget() override;

    /// Blur amount in percent. setValue does not emit valueChanged.
    void setValue(double percent);
    double value() const;

Q_SIGNALS:
    void valueChanged(double percent);

private:
    std::unique_ptr<Ui::BlurParamsWidget> _ui;
};

} // namespace Linea::UI

#endif // LINEA_UI_BLUR_PARAMS_WIDGET_H
