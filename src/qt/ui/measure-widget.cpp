// SPDX-License-Identifier: GPL-2.0-or-later
/** @file MeasureWidget implementation. */

#include "measure-widget.h"

#include <QPushButton>
#include <QToolButton>

#include "desktop.h"
#include "measure-copy-options.h"
#include "measure-options.h"
#include "popup-menu.h"
#include "preferences.h"
#include "ui/tools/measure-tool.h"
#include "ui_measure-widget.h"
#include "widget-utils.h"

namespace Linea::UI {

using Inkscape::Preferences;
using Inkscape::UI::Tools::MeasureTool;

MeasureWidget::MeasureWidget(QWidget* parent)
    : QWidget(parent)
    , _ui(std::make_unique<Ui::MeasureWidget>()) {
    _ui->setupUi(this);
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);

    auto bindToggle = [this](QPushButton* btn, const char* path, bool fallback) {
        btn->setChecked(Preferences::get()->getBool(path, fallback));
        connect(btn, &QPushButton::toggled, this, [this, path](bool checked) {
            Preferences::get()->setBool(path, checked);
            if (auto mt = getMeasureTool()) {
                mt->showCanvasItems();
            }
        });
    };

    bindToggle(_ui->only_selected_btn, "/tools/measure/only_selected", false);
    bindToggle(_ui->ignore_1st_and_last_btn, "/tools/measure/ignore_1st_and_last", true);
    bindToggle(_ui->inbetween_btn, "/tools/measure/show_in_between", true);
    bindToggle(_ui->show_hidden_btn, "/tools/measure/show_hidden", true);
    bindToggle(_ui->all_layers_btn, "/tools/measure/all_layers", true);

    auto callTool = [this](QAbstractButton* btn, void (MeasureTool::*method)()) {
        connect(btn, &QAbstractButton::clicked, this, [this, method] {
            if (auto mt = getMeasureTool()) {
                (mt->*method)();
            }
        });
    };

    callTool(_ui->reverse_btn, &MeasureTool::reverseKnots);
    callTool(_ui->to_phantom_btn, &MeasureTool::toPhantom);
    callTool(_ui->to_guides_btn, &MeasureTool::toGuides);
    callTool(_ui->to_item_btn, &MeasureTool::toItem);
    callTool(_ui->mark_dimension_btn, &MeasureTool::toMarkDimension);
    callTool(_ui->copyToClipboardBtn, &MeasureTool::copyToClipboard);

    connect(_ui->measureOptionsBtn, &QToolButton::clicked, this, &MeasureWidget::showOptionsPopup);
    connect(_ui->measureCopyOptionsBtn, &QToolButton::clicked, this, &MeasureWidget::showCopyOptionsPopup);

    fixColumnToolButtons(this, 2);
}

MeasureWidget::~MeasureWidget() = default;

void MeasureWidget::setDesktop(SPDesktop* desktop) {
    _desktop = desktop;
    if (_options) {
        _options->setDesktop(desktop);
    }
    if (_copyOptions) {
        _copyOptions->setDesktop(desktop);
    }
}

Inkscape::UI::Tools::MeasureTool* MeasureWidget::getMeasureTool() const {
    if (!_desktop) {
        return nullptr;
    }
    return dynamic_cast<Inkscape::UI::Tools::MeasureTool*>(_desktop->getTool());
}

void MeasureWidget::showOptionsPopup() {
    if (!_optionsPopup) {
        _options = new MeasureOptions(this);
        _options->setDesktop(_desktop);
        _optionsPopup = new PopupMenu(this);
        _optionsPopup->setContent(_options);
    }
    _optionsPopup->showBelowWidget(_ui->measureOptionsBtn);
}

void MeasureWidget::showCopyOptionsPopup() {
    if (!_copyOptionsPopup) {
        _copyOptions = new MeasureCopyOptions(this);
        _copyOptions->setDesktop(_desktop);
        _copyOptionsPopup = new PopupMenu(this);
        _copyOptionsPopup->setContent(_copyOptions);
    }
    _copyOptionsPopup->showBelowWidget(_ui->measureCopyOptionsBtn);
}

} // namespace Linea::UI
