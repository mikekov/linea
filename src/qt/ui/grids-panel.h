// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * GridsPanel — list of document grids with incremental add/remove (Qt version).
 */

#ifndef LINEA_UI_GRIDS_PANEL_H
#define LINEA_UI_GRIDS_PANEL_H

#include <QWidget>
#include <memory>
#include <sigc++/scoped_connection.h>

class SPDocument;
class SPGrid;
class SPNamedView;

namespace Ui {
class GridsPanel;
}

namespace Linea::UI {

class GridWidget;

/**
 * Passive panel that displays a list of document grids.
 *
 * Grids are added and removed incrementally via update() rather than
 * rebuilt in bulk.  set_namedview() must be called (once) so that
 * newly-created grids can bind to the named view.
 */
class GridsPanel : public QWidget {
    Q_OBJECT

public:
    explicit GridsPanel(QWidget* parent = nullptr);
    ~GridsPanel() override;

    void setNamedview(SPNamedView* namedview);
    void update(SPNamedView* namedview);

private:
    void addGrid(SPGrid* grid);
    void updatePlaceholder();

    void watchDocument();

    // Number of grid widgets currently in the list layout.
    int gridWidgetCount() const;

    SPNamedView* _namedview = nullptr;
    SPDocument* _document = nullptr;
    sigc::scoped_connection _resourcesChanged;
    std::unique_ptr<Ui::GridsPanel> _ui;
};

} // namespace Linea::UI

#endif // LINEA_UI_GRIDS_PANEL_H
