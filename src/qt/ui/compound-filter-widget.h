// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * CompoundFilterWidget — parameters UI for a filter section with no
 * dedicated controls (compound or unrecognized filters).
 *
 * Shows the filter's display name (or a generic label) plus a button
 * that asks to open the filter editor; layout lives in
 * compound-filter-widget.ui.
 */

#ifndef LINEA_UI_COMPOUND_FILTER_WIDGET_H
#define LINEA_UI_COMPOUND_FILTER_WIDGET_H

#include <QWidget>
#include <memory>

namespace Ui {
class CompoundFilterWidget;
}

namespace Linea::UI {

class CompoundFilterWidget : public QWidget {
    Q_OBJECT

public:
    explicit CompoundFilterWidget(QWidget* parent = nullptr);
    ~CompoundFilterWidget() override;

    /// The filter's display name; empty shows a generic "Authored filter".
    void setFilterName(const QString& name);

Q_SIGNALS:
    void openEditorRequested();

private:
    std::unique_ptr<Ui::CompoundFilterWidget> _ui;
};

} // namespace Linea::UI

#endif // LINEA_UI_COMPOUND_FILTER_WIDGET_H
