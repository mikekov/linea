// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * Menu-style list of single-item path operations for the toolbar popup button.
 */

#ifndef LINEA_UI_PATH_OPERATIONS_SINGLE_POPUP_H
#define LINEA_UI_PATH_OPERATIONS_SINGLE_POPUP_H

#include <memory>

#include "operations-popup.h"

QT_BEGIN_NAMESPACE
namespace Ui {
class PathOperationsSinglePopup;
}
QT_END_NAMESPACE

namespace Inkscape {
class Selection;
}

namespace Linea::UI {

/**
 * Single-item path operations as a grid of icon + label tiles.
 * Each button triggers the corresponding app action via ActionRegistry.
 */
class PathOperationsSinglePopup : public OperationsPopup {
    Q_OBJECT

public:
    explicit PathOperationsSinglePopup(QWidget* parent = nullptr);
    ~PathOperationsSinglePopup() override;

    /// Enable/disable each tile for the given selection — the ops have
    /// different item requirements, and ops that would reproduce their
    /// input unchanged are disabled rather than silently no-oping.
    void updateButtons(Inkscape::Selection* sel);

private:
    std::unique_ptr<Ui::PathOperationsSinglePopup> _ui;
};

} // namespace Linea::UI

#endif // LINEA_UI_PATH_OPERATIONS_SINGLE_POPUP_H
