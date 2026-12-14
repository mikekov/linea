// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * MeasureOptions - Display and clipboard options for the measure tool.
 *
 * Combines the settings of the GTK MeasureToolSettings dialog and the
 * numeric toolbar options (font size, precision, scale, units, offset).
 * The numeric options are stored directly under /tools/measure; the
 * display and copy options are stored under the path written to
 * /tools/measure/MTSpath so MeasureTool can find them.
 */

#ifndef LINEA_UI_MEASURE_OPTIONS_H
#define LINEA_UI_MEASURE_OPTIONS_H

#include <QWidget>
#include <memory>

class SPDesktop;

namespace Ui {
class MeasureOptions;
}

namespace Linea {
namespace UI {

class UnitTracker;

class MeasureOptions : public QWidget {
    Q_OBJECT

public:
    explicit MeasureOptions(QWidget* parent = nullptr);
    ~MeasureOptions() override;

    void setDesktop(SPDesktop* desktop);

private:
    void refreshCanvasItems();

    std::unique_ptr<Ui::MeasureOptions> _ui;
    std::unique_ptr<UnitTracker> _unitTracker;
    SPDesktop* _desktop = nullptr;
    bool _unitSet = false;
};

} // namespace UI
} // namespace Linea

#endif // LINEA_UI_MEASURE_OPTIONS_H
