// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * TransformPanel — move/scale/rotate/skew and matrix transform panel
 */
/*
 * Authors:
 *   Mike Kowalski
 *
 * Copyright (C) 2025-2026 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "transform-panel.h"

#include <QCheckBox>
#include <QPushButton>
#include <QStackedWidget>
#include <QToolButton>
#include <algorithm>
#include <2geom/affine.h>

#include "desktop.h"
#include "document-undo.h"
#include "linked-number-pair.h"
#include "number-edit.h"
#include "preferences.h"
#include "selection.h"
#include "tab-strip.h"
#include "ui_transform-panel.h"
#include "util-string/context-string.h"
#include "util/transform-objects.h"

using Inkscape::DocumentUndo;
using Inkscape::Preferences;

namespace Linea::UI {

static constexpr const char* kPrefPage = "/panels/transform/current-page";
static constexpr const char* kPrefReplaceMatrix = "/panels/transform/replace-matrix";
static constexpr const char* kPrefLinkedScale = "/panels/transform/linked-scale";

TransformPanel::TransformPanel(QWidget* parent)
    : QWidget(parent)
    , _ui(std::make_unique<Ui::TransformPanel>()) {
    _ui->setupUi(this);

    // restore persisted state before setting up UI that reads it
    _ui->scalePair->setLinked(Preferences::get()->getBool(kPrefLinkedScale, false));
    _curPage = Preferences::get()->getInt(kPrefPage, PageTransforms);
    _ui->currentMatrix->setChecked(Preferences::get()->getBool(kPrefReplaceMatrix, false));

    setupTabStrip();
    setupConnections();

    resetToDefaults();
    showPage(_curPage);
}

TransformPanel::~TransformPanel() = default;

void TransformPanel::setupTabStrip() {
    auto tabs = _ui->tabStrip;
    tabs->setRearrangingTabs(TabStrip::Rearrange::Never);
    tabs->setShowLabels(TabStrip::ShowLabels::Always);
    tabs->setShowCloseButton(false);

    _tabTransform = tabs->addTab(tr("Transform"), "dialog-transform");
    _tabMatrix = tabs->addTab(tr("Matrix"), "matrix");

    connect(tabs, &TabStrip::tabSelectRequested, this, [this](QWidget* tab) {
        _ui->tabStrip->selectTab(*tab);
        auto page = (tab == _tabTransform) ? PageTransforms : PageMatrix;
        showPage(page);
        Preferences::get()->setInt(kPrefPage, page);
    });
}

void TransformPanel::setupConnections() {
    // Apply / Duplicate buttons
    connect(_ui->applyBtn, &QPushButton::clicked, this, [this] { onApply(false); });
    connect(_ui->duplicateBtn, &QPushButton::clicked, this, [this] { onApply(true); });

    // Reset button
    connect(_ui->resetBtn, &QToolButton::clicked, this, [this] { resetToDefaults(); });

    // Scale link; the widget handles mirroring via copyLinked
    connect(_ui->scalePair, &LinkedNumberPair::linkToggled, this,
            [this](bool linked) { Preferences::get()->setBool(kPrefLinkedScale, linked); });

    // current-matrix checkbox
    connect(_ui->currentMatrix, &QCheckBox::toggled, this, [this](bool checked) {
        if (!_desktop) return;
        Preferences::get()->setBool(kPrefReplaceMatrix, checked);
        if (checked) {
            updateUi(*_desktop->getSelection());
        } else {
            clearMatrix();
        }
    });
}

void TransformPanel::setDesktop(SPDesktop* desktop) {
    _desktop = desktop;
}

void TransformPanel::updateUi(Inkscape::Selection& selection) {
    const bool enable = !selection.isEmpty();

    if (enable && _ui->currentMatrix->isChecked()) {
        // fill matrix from the first selected item
        const auto& m = selection.items().front()->transform;
        _ui->matrixA->setValue(m[0]);
        _ui->matrixB->setValue(m[1]);
        _ui->matrixC->setValue(m[2]);
        _ui->matrixD->setValue(m[3]);
        _ui->matrixE->setValue(m[4]);
        _ui->matrixF->setValue(m[5]);
    }

    // switch replace-matrix label for single vs. multi selection
    _ui->replaceMatrixStack->setCurrentIndex(selection.size() > 1 ? 1 : 0);

    // "transform each separately" only makes sense with multiple objects
    _ui->objSeparately->setVisible(selection.size() > 1);

    _ui->applyBtn->setEnabled(enable);
    _ui->duplicateBtn->setEnabled(enable);
}

void TransformPanel::setPage(int page) {
    showPage(page);
}

// ── private ──────────────────────────────────────────────────────────────────

void TransformPanel::showPage(int page) {
    _curPage = page;
    _ui->transformPage->setVisible(page == PageTransforms);
    _ui->transformPage->setEnabled(page == PageTransforms);
    _ui->matrixPage->setVisible(page == PageMatrix);
    _ui->matrixPage->setEnabled(page == PageMatrix);

    auto tab = (page == PageTransforms) ? _tabTransform : _tabMatrix;
    if (tab) _ui->tabStrip->selectTab(*tab);
}

void TransformPanel::resetToDefaults() {
    _ui->currentMatrix->setChecked(false);
    clearMatrix();

    _ui->moveX->setValue(0);
    _ui->moveY->setValue(0);
    _ui->relativeMove->setChecked(true);
    _ui->rotate->setValue(0);
    _ui->scalePair->first()->setValue(100);
    _ui->scalePair->second()->setValue(100);
    _ui->skewX->setValue(0);
    _ui->skewY->setValue(0);
}

void TransformPanel::clearMatrix() {
    _ui->matrixA->setValue(1);
    _ui->matrixB->setValue(0);
    _ui->matrixC->setValue(0);
    _ui->matrixD->setValue(1);
    _ui->matrixE->setValue(0);
    _ui->matrixF->setValue(0);
}

void TransformPanel::onApply(bool duplicate) {
    SelectionTransformRequest request;
    request.duplicate = duplicate;
    request.matrix_mode = _curPage == PageMatrix;
    request.replace_matrix = _ui->currentMatrix->isChecked();
    // read matrix values before duplicating (duplicate can change selection)
    request.matrix = Geom::Affine(_ui->matrixA->value(), _ui->matrixB->value(), _ui->matrixC->value(),
                                  _ui->matrixD->value(), _ui->matrixE->value(), _ui->matrixF->value());
    // PageTransforms
    request.separately = _ui->objSeparately->isChecked();
    request.relative_move = _ui->relativeMove->isChecked();
    request.move_x = _ui->moveX->value();
    request.move_y = _ui->moveY->value();
    request.angle = _ui->rotate->value();
    request.scale_x = _ui->scalePair->first()->value();
    request.scale_y = _ui->scalePair->second()->value();
    request.skew_x = _ui->skewX->value();
    request.skew_y = _ui->skewY->value();
    transform_selection(_desktop, request);
}

} // namespace Linea::UI
