// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * GroupWidget - Widget for editing object groups.
 */

#ifndef LINEA_UI_GROUP_WIDGET_H
#define LINEA_UI_GROUP_WIDGET_H

#include <QWidget>
#include <memory>

QT_BEGIN_NAMESPACE
namespace Ui {
class GroupWidget;
}
QT_END_NAMESPACE

namespace Linea {

namespace Props {
class Binder;
}

namespace UI {

/**
 * Widget for editing object groups.
 *
 * Uses a grid layout (see group-widget.ui).
 */
class GroupWidget : public QWidget {
    Q_OBJECT

public:
    explicit GroupWidget(QWidget* parent = nullptr);
    ~GroupWidget() override;

    void bind(Props::Binder& binder);

private:
    std::unique_ptr<Ui::GroupWidget> _ui;
};

} // namespace UI
} // namespace Linea

#endif // LINEA_UI_GROUP_WIDGET_H
