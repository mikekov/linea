// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * ObjectTreeToolbar implementation.
 *
 *//*
 * Authors:
 *   see git history
 *
 * Copyright (C) 2026 Authors
 */

#include "object-tree-toolbar.h"

#include <QIcon>
#include <QLineEdit>
#include <QToolButton>

// #include "layer-selector.h"
#include "object-tree-view.h"
#include "ui_object-tree-toolbar.h"

namespace Linea::UI {

ObjectTreeToolbar::ObjectTreeToolbar(QWidget* parent)
    : QWidget(parent)
    , _ui(std::make_unique<Ui::ObjectTreeToolbar>()) {
    _ui->setupUi(this);

    _ui->toolbar->setDefaultButtonSize(24);
    _ui->toolbar->setMargins(0, 0, 0, 0);
    static const auto actions = std::to_array<const char*>({
        "layer-new-above",
        "layer-new-below",
        "layer-new-child",
        "-",
        "layer-duplicate",
        // "layer-delete",
        // "layer-rename",
    });
    _ui->toolbar->addSplitMenuButton(actions, "layer-new");
    // _ui->toolbar->addButton("layer-raise");
    // _ui->toolbar->addButton("layer-lower");
    _ui->toolbar->addSpace();
    _ui->toolbar->addButton("object-tree-toggle-expansion");
    _ui->toolbar->addButton("object-tree-toggle-layers-only");
    _ui->toolbar->addStretch();
    static const auto settings_actions = std::to_array<const char*>({
        "object-tree-toggle-expand-to-layer",
        "object-tree-toggle-fade-others"
    });
    _ui->toolbar->addButton(settings_actions, QIcon(":/icons/extra-settings"), tr("Settings"));

    _ui->toolbar->addButton("dialog-toggle-xml");
    // Action buttons emit signals for the client to handle
    // connect(_ui->moveUpButton, &QToolButton::clicked, this, &ObjectTreeToolbar::moveUpRequested);
    // connect(_ui->moveDownButton, &QToolButton::clicked, this, &ObjectTreeToolbar::moveDownRequested);
}

ObjectTreeToolbar::~ObjectTreeToolbar() = default;

void ObjectTreeToolbar::connectToView(ObjectTreeView* view) {
    _view = view;
}

} // namespace Linea::UI
