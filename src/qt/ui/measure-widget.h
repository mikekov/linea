// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * MeasureWidget - Widget for measure tool options.
 *
 * Hosts the toggle and action buttons from the GTK measure toolbar;
 * all other options are delegated to MeasureOptions, shown in a popup
 * from the options button.
 */

#ifndef LINEA_UI_MEASURE_WIDGET_H
#define LINEA_UI_MEASURE_WIDGET_H

#include <QWidget>
#include <memory>

class SPDesktop;

namespace Inkscape {
namespace UI {
namespace Tools {
class MeasureTool;
}
} // namespace UI
} // namespace Inkscape

namespace Ui {
class MeasureWidget;
}

namespace Linea {
namespace UI {

class MeasureCopyOptions;
class MeasureOptions;
class PopupMenu;

class MeasureWidget : public QWidget {
    Q_OBJECT

public:
    explicit MeasureWidget(QWidget* parent = nullptr);
    ~MeasureWidget() override;

    void setDesktop(SPDesktop* desktop);

private:
    Inkscape::UI::Tools::MeasureTool* getMeasureTool() const;
    void showOptionsPopup();
    void showCopyOptionsPopup();

    std::unique_ptr<Ui::MeasureWidget> _ui;
    SPDesktop* _desktop = nullptr;
    MeasureOptions* _options = nullptr;
    MeasureCopyOptions* _copyOptions = nullptr;
    PopupMenu* _optionsPopup = nullptr;
    PopupMenu* _copyOptionsPopup = nullptr;
};

} // namespace UI
} // namespace Linea

#endif // LINEA_UI_MEASURE_WIDGET_H
