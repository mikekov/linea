// SPDX-License-Identifier: GPL-2.0-or-later
/** @file MeasureOptions implementation. */

#include "measure-options.h"

#include <QCheckBox>

#include "desktop.h"
#include "icon-combobox.h"
#include "number-edit.h"
#include "object/sp-namedview.h"
#include "preferences.h"
#include "ui/tools/measure-tool.h"
#include "ui_measure-options.h"
#include "unit-tracker.h"

namespace Linea::UI {

using Inkscape::Preferences;
using Inkscape::UI::Tools::MeasureTool;

namespace {
const char* const SETTINGS_PATH = "/tools/measure/options";
} // namespace

MeasureOptions::MeasureOptions(QWidget* parent)
    : QWidget(parent)
    , _ui(std::make_unique<Ui::MeasureOptions>())
    , _unitTracker(std::make_unique<UnitTracker>(Inkscape::Util::UNIT_TYPE_LINEAR, this)) {
    _ui->setupUi(this);

    auto prefs = Preferences::get();
    // MeasureTool looks up the display and copy settings under this path.
    prefs->setString("/tools/measure/MTSpath", SETTINGS_PATH);
    const std::string settingsPath = SETTINGS_PATH;

    auto configure = [this](NumberEdit* spin, const char* path, double fallback, double minimum, double maximum,
                            int decimals, double step) {
        spin->setRange(minimum, maximum);
        spin->setDecimals(decimals);
        spin->setKeptFractionDigits(decimals);
        spin->setSingleStep(step);
        spin->setValue(Preferences::get()->getDouble(path, fallback));
        connect(spin, &NumberEdit::valueChanged, this, [this, path](double value) {
            Preferences::get()->setDouble(path, value);
            refreshCanvasItems();
        });
    };
    configure(_ui->fontSizeEdit, "/tools/measure/fontsize", 10.0, 1, 36, 2, 1);
    configure(_ui->scaleEdit, "/tools/measure/scale", 100.0, 0, 90000, 3, 1);
    configure(_ui->offsetEdit, "/tools/measure/offset", 5.0, 0, 90000, 2, 1);
    _ui->scaleEdit->setSuffix("%");

    _ui->precisionEdit->setRange(0, 10);
    _ui->precisionEdit->setDecimals(0);
    _ui->precisionEdit->setSingleStep(1);
    _ui->precisionEdit->setValue(prefs->getInt("/tools/measure/precision", 2));
    connect(_ui->precisionEdit, &NumberEdit::valueChanged, this, [this](double value) {
        Preferences::get()->setInt("/tools/measure/precision", static_cast<int>(value));
        refreshCanvasItems();
    });

    _unitTracker->attachCombo(_ui->unitCombo);
    connect(_unitTracker.get(), &UnitTracker::unitChanged, this, [this](const Inkscape::Util::Unit* unit) {
        if (!unit) {
            return;
        }
        Preferences::get()->setString("/tools/measure/unit", unit->abbr);
        refreshCanvasItems();
    });

    auto bindCheck = [this, &settingsPath](QCheckBox* check, const char* key, bool fallback, bool refresh) {
        const std::string path = settingsPath + "/" + key;
        check->setChecked(Preferences::get()->getBool(path, fallback));
        connect(check, &QCheckBox::toggled, this, [this, path, refresh](bool checked) {
            Preferences::get()->setBool(path, checked);
            if (refresh) {
                refreshCanvasItems();
            }
        });
    };

    bindCheck(_ui->showAngleCheck, "show_angle", true, true);
    bindCheck(_ui->showDeltasCheck, "show_deltas", false, true);
    bindCheck(_ui->deltasLabelCheck, "show_deltas_label", false, true);
    bindCheck(_ui->segmentsLabelCheck, "show_segments_label", false, true);

    const std::string segLenPath = settingsPath + "/segments_min_length";
    _ui->segMinLengthEdit->setRange(0, 100);
    _ui->segMinLengthEdit->setDecimals(2);
    _ui->segMinLengthEdit->setSingleStep(0.1);
    _ui->segMinLengthEdit->setValue(prefs->getDouble(segLenPath, 0.1));
    connect(_ui->segMinLengthEdit, &NumberEdit::valueChanged, this, [this, segLenPath](double value) {
        Preferences::get()->setDouble(segLenPath, value);
        refreshCanvasItems();
    });
}

MeasureOptions::~MeasureOptions() = default;

void MeasureOptions::setDesktop(SPDesktop* desktop) {
    _desktop = desktop;
    if (_desktop && !_unitSet) {
        auto namedView = _desktop->getNamedView();
        const Glib::ustring fallback =
            namedView && namedView->getDisplayUnit() ? namedView->getDisplayUnit()->abbr : "px";
        _unitTracker->setActiveUnitByAbbr(Preferences::get()->getString("/tools/measure/unit", fallback).c_str());
        _unitSet = true;
    }
}

void MeasureOptions::refreshCanvasItems() {
    if (_desktop) {
        if (auto mt = dynamic_cast<MeasureTool*>(_desktop->getTool())) {
            mt->showCanvasItems();
        }
    }
}

} // namespace Linea::UI
