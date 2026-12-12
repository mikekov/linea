// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * GroupWidget implementation.
 */

#include "group-widget.h"

#include <QPushButton>

#include "actions/action-registry.h"
#include "props/binder.h"
#include "ui_group-widget.h"

namespace Linea::UI {

GroupWidget::GroupWidget(QWidget* parent)
    : QWidget(parent)
    , _ui(std::make_unique<Ui::GroupWidget>()) {
    _ui->setupUi(this);

    auto& registry = ActionRegistry::get();
    auto connect_action = [this, &registry](QAbstractButton* button, const char* id) {
        if (auto action = registry.action(id)) {
            connect(button, &QAbstractButton::clicked, this, [action] { action->trigger(); });
        }
    };

    connect_action(_ui->enterGroupButton, "selection-group-enter");
    connect_action(_ui->groupToLayerButton, "layer-from-group");
}

GroupWidget::~GroupWidget() = default;

void GroupWidget::bind(Props::Binder& binder) {
    using namespace Props;
    binder.visibleWhen(this, Cond::allOf<&Counts::groups>);
    // Entering a group only makes sense for a single group.
    binder.enableWhen(_ui->enterGroupButton, Cond::singleSelection);
}

} // namespace Linea::UI
