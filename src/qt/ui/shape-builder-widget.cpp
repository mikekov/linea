// SPDX-License-Identifier: GPL-2.0-or-later
/** @file ShapeBuilderWidget implementation. */

#include "shape-builder-widget.h"

#include <QPushButton>

#include "actions/action-registry.h"
#include "ui_shape-builder-widget.h"

namespace Linea::UI {

ShapeBuilderWidget::ShapeBuilderWidget(QWidget* parent)
    : QWidget(parent)
    , _ui(std::make_unique<Ui::ShapeBuilderWidget>()) {
    _ui->setupUi(this);
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);

    auto& actions = ActionRegistry::get();
    connect(_ui->okButton, &QPushButton::clicked,
            actions.action("tool-shape-builder-accept"), &QAction::trigger);
    connect(_ui->cancelButton, &QPushButton::clicked,
            actions.action("tool-shape-builder-cancel"), &QAction::trigger);

    for (auto [button, id] : {
             std::pair{_ui->modeAddButton, "shapebuilder-additive-mode"},
             std::pair{_ui->modeSubtractButton, "shapebuilder-subtractive-mode"}}) {
        auto action = actions.action(id);
        connect(button, &QPushButton::clicked, action, &QAction::trigger);
        connect(action, &QAction::toggled, button, &QPushButton::setChecked);
        button->setChecked(action->isChecked());
    }
}

ShapeBuilderWidget::~ShapeBuilderWidget() = default;

void ShapeBuilderWidget::setDesktop(SPDesktop* desktop) {
    _desktop = desktop;
}

} // namespace Linea::UI
