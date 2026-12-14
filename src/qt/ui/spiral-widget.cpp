// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * SpiralWidget implementation.
 *
 *//*
 * Authors:
 *   see git history
 *
 * Copyright (C) 2026 Authors
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "spiral-widget.h"

#include "props/binder.h"
#include "ui_spiral-widget.h"
#include "widget-utils.h"

namespace Linea::UI {

SpiralWidget::SpiralWidget(QWidget* parent)
    : QWidget(parent)
    , _ui(std::make_unique<Ui::SpiralWidget>()) {
    _ui->setupUi(this);
    fixColumnToolButtons(this);

    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
}

SpiralWidget::~SpiralWidget() = default;

void SpiralWidget::bind(Props::Binder& binder) {
    binder.bind(Props::spiral_revolution, _ui->turnsEdit);
    binder.bind(Props::spiral_expansion, _ui->divergenceEdit);

    // Shown when the selection consists solely of spirals.
    binder.visibleWhen(this, Props::Cond::allOf<&Props::Counts::spirals>);
}

} // namespace Linea::UI
