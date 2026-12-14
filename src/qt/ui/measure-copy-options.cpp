// SPDX-License-Identifier: GPL-2.0-or-later
/** @file MeasureCopyOptions implementation. */

#include "measure-copy-options.h"

#include <QCheckBox>

#include "desktop.h"
#include "preferences.h"
#include "ui_measure-copy-options.h"

namespace Linea::UI {

using Inkscape::Preferences;

namespace {
const char* const SETTINGS_PATH = "/tools/measure/options";
} // namespace

MeasureCopyOptions::MeasureCopyOptions(QWidget* parent)
    : QWidget(parent)
    , _ui(std::make_unique<Ui::MeasureCopyOptions>()) {
    _ui->setupUi(this);

    const std::string settingsPath = SETTINGS_PATH;
    auto bindCheck = [&settingsPath](QCheckBox* check, const char* key, bool fallback) {
        const std::string path = settingsPath + "/" + key;
        check->setChecked(Preferences::get()->getBool(path, fallback));
        QObject::connect(check, &QCheckBox::toggled, check,
                         [path](bool checked) { Preferences::get()->setBool(path, checked); });
    };

    bindCheck(_ui->labelsCheck, "labels", true);
    bindCheck(_ui->unitsCheck, "units", true);
    bindCheck(_ui->tabsCheck, "tabs", true);
    bindCheck(_ui->lengthCheck, "length", true);
    bindCheck(_ui->betweenCheck, "between", true);
    bindCheck(_ui->dXCheck, "dX", true);
    bindCheck(_ui->dYCheck, "dY", true);
    bindCheck(_ui->angleCheck, "angle", true);
    bindCheck(_ui->segmentsCheck, "segments", true);
    bindCheck(_ui->shapeWidthCheck, "shape_width", true);
    bindCheck(_ui->shapeHeightCheck, "shape_height", true);
    bindCheck(_ui->shapeXCheck, "shape_X", true);
    bindCheck(_ui->shapeYCheck, "shape_Y", true);
    bindCheck(_ui->shapeLengthCheck, "shape_length", true);
}

MeasureCopyOptions::~MeasureCopyOptions() = default;

void MeasureCopyOptions::setDesktop(SPDesktop* desktop) {
    _desktop = desktop;
}

} // namespace Linea::UI
