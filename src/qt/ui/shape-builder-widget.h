// SPDX-License-Identifier: GPL-2.0-or-later
/** @file Shape Builder tool options widget. */

#ifndef LINEA_UI_SHAPE_BUILDER_WIDGET_H
#define LINEA_UI_SHAPE_BUILDER_WIDGET_H

#include <QWidget>
#include <memory>

class SPDesktop;

namespace Ui {
class ShapeBuilderWidget;
}

namespace Linea::UI {

class ShapeBuilderWidget : public QWidget {
    Q_OBJECT
public:
    explicit ShapeBuilderWidget(QWidget* parent = nullptr);
    ~ShapeBuilderWidget() override;
    void setDesktop(SPDesktop* desktop);

private:
    std::unique_ptr<Ui::ShapeBuilderWidget> _ui;
    SPDesktop* _desktop = nullptr;
};

} // namespace Linea::UI

#endif // LINEA_UI_SHAPE_BUILDER_WIDGET_H
