// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * RightPanel — the right collapsible panel (properties + symbols).
 */

#ifndef LINEA_UI_DESKTOP_RIGHT_PANEL_H
#define LINEA_UI_DESKTOP_RIGHT_PANEL_H

#include <QToolButton>
#include <sigc++/scoped_connection.h>

#include "ui/widget/collapsible-panel.h"

class QStackedWidget;
class QSettings;
class SPDesktop;

namespace Linea::UI {

class DocumentPropertiesPanel;
class NumberEdit;
class Toolbar;

class RightPanel : public CollapsiblePanel {
    Q_OBJECT

public:
    explicit RightPanel(QWidget* parent = nullptr);
    ~RightPanel() override;

    DocumentPropertiesPanel* propertiesPanel() const { return _propertiesPanel; }

    /// Zoom controls (accessed by desktop-widget for zoom display updates).
    void updateZoom(double zoom);

    // update canvas rotation display
    void updateRotation(double angle);

    /// Update content for a new active desktop (or null to clear).
    void setDesktop(SPDesktop* desktop);
    void clear();

    /// Flush against the window's bottom edge while docked.
    void setDocked(bool docked) override;

    void saveSettings(QSettings& settings);
    void restoreSettings(QSettings& settings);

Q_SIGNALS:
    /// Emitted when the user types a new zoom value in the zoom edit.
    void zoomChanged(double zoom);
    void rotationChanged(double angle);

private:
    void buildUi();
    /// Build the header toolbar. Call after actions are registered.
    void buildHeader();
    void setHeaderEnabled(bool enabled);
    /// Refresh the display button icon to match the canvas display mode.
    void updateDisplayMode();

    DocumentPropertiesPanel* _propertiesPanel = nullptr;
    QStackedWidget* _panelStack = nullptr;
    QToolButton* _zoomButton = nullptr;
    NumberEdit* _zoomEdit = nullptr;
    QToolButton* _displayButton = nullptr;
    NumberEdit* _rotationEdit = nullptr;
    Toolbar* _toolbar = nullptr;
    SPDesktop* _desktop = nullptr;
    sigc::scoped_connection _displayChangedConnection;
    sigc::scoped_connection _pixelPreviewConnection;
    int _floatingBottomMargin = 0;
    bool _hasDesktop = false;
};

} // namespace Linea::UI

#endif // LINEA_UI_DESKTOP_RIGHT_PANEL_H
