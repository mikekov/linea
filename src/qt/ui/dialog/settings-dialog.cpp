// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * @brief SettingsDialog implementation.
 */

#include "settings-dialog.h"

#include <QCheckBox>
#include <QGuiApplication>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>
#include <QSlider>
#include <QStyle>
#include <QStyleHints>

#include "linea-application.h"
#include "preferences.h"
#include "qt/ui/handle-preview.h"
#include "qt/ui/theme.h"
#include "ui/util.h"
#include "ui_settings-dialog.h"

namespace Linea::UI {

namespace {

void applyTheme(ThemeMode mode, QSettings& settings) {
    settings.setValue("dark-theme", static_cast<int>(mode));
    if (mode == ThemeMode::System) {
        // Unpin the scheme so colorScheme() reports the real system state.
        QApplication::styleHints()->setColorScheme(Qt::ColorScheme::Unknown);
        setApplicationTheme(
            QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark, true);
    } else {
        setApplicationTheme(mode == ThemeMode::Dark, false);
    }
}

} // namespace

SettingsDialog::SettingsDialog(QWidget* parent)
    : QDialog(parent)
    , _ui(std::make_unique<Ui::SettingsDialog>()) {
    _ui->setupUi(this);

    // uic applies "class" in retranslateUi(), which runs after the tab pages
    // were already polished by addTab() — repolish so class-based stylesheet
    // rules (e.g. .settings-label) take effect inside the tab widget.
    for (auto w : findChildren<QWidget*>()) {
        if (w->property("class").isValid()) {
            w->style()->unpolish(w);
            w->style()->polish(w);
        }
    }

    auto& settings = LINEA_APP.settings();
    switch (static_cast<ThemeMode>(settings.value("dark-theme", 0).toInt())) {
        case ThemeMode::Dark:
            _ui->darkRadio->setChecked(true);
            break;
        case ThemeMode::Light:
            _ui->lightRadio->setChecked(true);
            break;
        default:
            _ui->systemRadio->setChecked(true);
            break;
    }

    connect(_ui->systemRadio, &QRadioButton::clicked, this, [&settings] {
        applyTheme(ThemeMode::System, settings);
    });
    connect(_ui->darkRadio, &QRadioButton::clicked, this, [&settings] {
        applyTheme(ThemeMode::Dark, settings);
    });
    connect(_ui->lightRadio, &QRadioButton::clicked, this, [&settings] {
        applyTheme(ThemeMode::Light, settings);
    });

    auto prefs = Linea::Preferences::get();
    constexpr auto opengl_pref = "/options/rendering/request_opengl";
    if (prefs->getBool(opengl_pref, false)) {
        _ui->gpuRadio->setChecked(true);
    } else {
        _ui->softwareRadio->setChecked(true);
    }
    connect(_ui->gpuRadio, &QRadioButton::clicked, this, [prefs] {
        prefs->setBool(opengl_pref, true);
    });
    connect(_ui->softwareRadio, &QRadioButton::clicked, this, [prefs] {
        prefs->setBool(opengl_pref, false);
    });

    constexpr auto grabsize_pref = "/options/grabsize/value";
    auto grabsize = prefs->getIntLimited(grabsize_pref, 7, 3, 15);
    _ui->handleSizeSlider->setValue(grabsize);
    _ui->handleSizeValue->setText(QString::number(grabsize));
    auto updatePreview = [this] {
        _ui->handlePreview->setPixmap(draw_handles_preview(devicePixelRatioF()));
    };
    updatePreview();
    connect(
        _ui->handleSizeSlider, &QSlider::valueChanged, this,
        [this, prefs, updatePreview](int value) {
            prefs->setInt(grabsize_pref, value);
            _ui->handleSizeValue->setText(QString::number(value));
            updatePreview();
        });

    constexpr auto mono_font_pref = "/dialogs/xml/mono-font";
    _ui->monoFontCheck->setChecked(prefs->getBool(mono_font_pref, true));
    connect(_ui->monoFontCheck, &QCheckBox::toggled, this, [prefs](bool checked) {
        prefs->setBool(mono_font_pref, checked);
    });

    if (prefs->getBool(Linea::UI::PANEL_BORDER_PREF, false)) {
        _ui->panelBorderRadio->setChecked(true);
    } else {
        _ui->panelShadowRadio->setChecked(true);
    }
    connect(_ui->panelBorderRadio, &QRadioButton::clicked, this, [prefs] {
        prefs->setBool(Linea::UI::PANEL_BORDER_PREF, true);
    });
    connect(_ui->panelShadowRadio, &QRadioButton::clicked, this, [prefs] {
        prefs->setBool(Linea::UI::PANEL_BORDER_PREF, false);
    });

    constexpr auto rgb_hex_pref = "/options/svgoutput/rgb_hex_colors";
    if (prefs->getBool(rgb_hex_pref, true)) {
        _ui->hexColorsRadio->setChecked(true);
    } else {
        _ui->verbatimColorsRadio->setChecked(true);
    }
    connect(_ui->hexColorsRadio, &QRadioButton::clicked, this, [prefs] {
        prefs->setBool(rgb_hex_pref, true);
    });
    connect(_ui->verbatimColorsRadio, &QRadioButton::clicked, this, [prefs] {
        prefs->setBool(rgb_hex_pref, false);
    });

#ifdef __APPLE__
    // window surface color space — picked up by applyPreferredColorSpace()
    // and displaySurfaceIsP3() at startup (src/qt/util/surface-format.cpp)
    constexpr auto cs_pref = "/options/displayprofile/colorspace";
    const auto cs = prefs->getString(cs_pref).lowercase();
    if (cs == "displayp3" || cs == "p3") {
        _ui->p3SurfaceRadio->setChecked(true);
    } else {
        _ui->srgbSurfaceRadio->setChecked(true);
    }
    connect(_ui->p3SurfaceRadio, &QRadioButton::clicked, this, [prefs] {
        prefs->setString(cs_pref, "p3");
    });
    connect(_ui->srgbSurfaceRadio, &QRadioButton::clicked, this, [prefs] {
        prefs->setString(cs_pref, "srgb");
    });
#else
    _ui->displayLabel->hide();
    _ui->srgbSurfaceRadio->hide();
    _ui->p3SurfaceRadio->hide();
#endif

    // The flag is read in main() after the event loop exits: reset() there
    // wipes stored prefs so the next launch falls back to skeleton defaults.
    // Resetting right away would silently detach every live pref observer.
    connect(_ui->resetButton, &QPushButton::clicked, this, [this] {
        if (QMessageBox::warning(
                this, tr("Reset Preferences"),
                tr("Reset all preferences to their default values?\n\n"
                   "This takes effect on next launch."),
                QMessageBox::Yes | QMessageBox::Cancel,
                QMessageBox::Cancel) == QMessageBox::Yes) {
            reset_preferences_on_exit = true;
            _ui->resetButton->setEnabled(false);
            _ui->resetButton->setToolTip(tr("Preferences will be reset on quit"));
        }
    });

    constexpr auto page_pref = "/dialogs/settings/page";
    _ui->tabWidget->setCurrentIndex(
        prefs->getIntLimited(page_pref, 0, 0, _ui->tabWidget->count() - 1));
    connect(_ui->tabWidget, &QTabWidget::currentChanged, this, [prefs](int index) {
        prefs->setInt(page_pref, index);
    });

    constexpr auto height_pref = "/dialogs/settings/height";
    resize(width(), prefs->getIntLimited(height_pref, 380, 380, 2000));
}

SettingsDialog::~SettingsDialog() = default;

void SettingsDialog::done(int r) {
    Linea::Preferences::get()->setInt("/dialogs/settings/height", height());
    QDialog::done(r);
}

} // namespace Linea::UI
