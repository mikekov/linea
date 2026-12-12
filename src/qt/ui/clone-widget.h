// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * CloneWidget — Qt widget for managing clones of a selected item.
 */

#ifndef LINEA_UI_CLONE_WIDGET_H
#define LINEA_UI_CLONE_WIDGET_H

#include <QWidget>
#include <memory>

namespace Ui {
class CloneWidget;
}

namespace Linea::Props {
class Binder;
}

namespace Linea::UI {

/**
 * Widget for viewing and managing clones linked to the selected object.
 */
class CloneWidget : public QWidget {
    Q_OBJECT

public:
    explicit CloneWidget(QWidget* parent = nullptr);
    ~CloneWidget() override;

    /// Declarative binding: drives visibility from the selection.
    void bind(Linea::Props::Binder& binder);

private:
    std::unique_ptr<Ui::CloneWidget> _ui;
};

} // namespace Linea::UI

#endif // LINEA_UI_CLONE_WIDGET_H
