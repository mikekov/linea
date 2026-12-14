// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * SpiralWidget - Widget for editing spiral turns and divergence.
 *
 */

#ifndef LINEA_UI_SPIRAL_WIDGET_H
#define LINEA_UI_SPIRAL_WIDGET_H

#include <QWidget>
#include <memory>

namespace Ui {
class SpiralWidget;
}

namespace Linea {

namespace Props {
class Binder;
}

namespace UI {

/**
 * Widget for editing spiral properties.
 *
 * Uses a vertical layout:
 * - Row 1: "Turns" and "Divergence" labels
 * - Row 2: NumberEdit widgets for revolution and expansion
 */
class SpiralWidget : public QWidget {
    Q_OBJECT

public:
    explicit SpiralWidget(QWidget* parent = nullptr);
    ~SpiralWidget() override;

    // Bind the turns/divergence edits; also installs
    // the visibility rule (shown when the selection is all spirals).
    void bind(Props::Binder& binder);

private:
    std::unique_ptr<Ui::SpiralWidget> _ui;
};

} // namespace UI
} // namespace Linea

#endif // LINEA_UI_SPIRAL_WIDGET_H
