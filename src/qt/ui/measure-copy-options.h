// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * MeasureCopyOptions - clipboard copy options for the measure tool.
 *
 * Port of the "Copy measurements as text" section of the GTK
 * MeasureToolSettings dialog: string formatting, which measurements and
 * shape info to copy, and the copy button. Settings are stored under the
 * path written to /tools/measure/MTSpath so MeasureTool can find them.
 */

#ifndef LINEA_UI_MEASURE_COPY_OPTIONS_H
#define LINEA_UI_MEASURE_COPY_OPTIONS_H

#include <QWidget>
#include <memory>

class SPDesktop;

namespace Ui {
class MeasureCopyOptions;
}

namespace Linea {
namespace UI {

class MeasureCopyOptions : public QWidget {
    Q_OBJECT

public:
    explicit MeasureCopyOptions(QWidget* parent = nullptr);
    ~MeasureCopyOptions() override;

    void setDesktop(SPDesktop* desktop);

private:
    std::unique_ptr<Ui::MeasureCopyOptions> _ui;
    SPDesktop* _desktop = nullptr;
};

} // namespace UI
} // namespace Linea

#endif // LINEA_UI_MEASURE_COPY_OPTIONS_H
