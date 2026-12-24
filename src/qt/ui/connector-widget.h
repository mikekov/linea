// SPDX-License-Identifier: GPL-2.0-or-later
/** @file Connector tool options widget. */

#ifndef LINEA_UI_CONNECTOR_WIDGET_H
#define LINEA_UI_CONNECTOR_WIDGET_H

#include <QWidget>
#include <memory>
#include <sigc++/connection.h>

#include "xml/node-observer.h"

class SPDesktop;

namespace Ui {
class ConnectorWidget;
}

namespace Linea::UI {

class ConnectorWidget
    : public QWidget
    , private Linea::XML::NodeObserver {
    Q_OBJECT
public:
    explicit ConnectorWidget(QWidget* parent = nullptr);
    ~ConnectorWidget() override;
    void setDesktop(SPDesktop* desktop);

private:
    void orthogonalToggled(bool orthogonal);
    void curvatureChanged(double curvature);
    void spacingChanged(double spacing);
    void selectionChanged();
    void notifyAttributeChanged(Linea::XML::Node& node, GQuark name, Linea::Util::ptr_shared oldValue,
                                Linea::Util::ptr_shared newValue) final;

    std::unique_ptr<Ui::ConnectorWidget> _ui;
    SPDesktop* _desktop = nullptr;
    sigc::connection _selectionChanged;
    bool _updating = false;
    Linea::XML::Node* _repr = nullptr;
};

} // namespace Linea::UI

#endif // LINEA_UI_CONNECTOR_WIDGET_H
