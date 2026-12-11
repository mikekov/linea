// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * RecolorPanel — widget listing the distinct colors of a selection for
 * immediate recoloring.
 */

#ifndef LINEA_UI_RECOLOR_PANEL_H
#define LINEA_UI_RECOLOR_PANEL_H

#include <QWidget>
#include <memory>

#include "flat-color.h"
#include "object-colors.h"
#include "ui/operation-blocker.h"

class SPDesktop;

namespace Inkscape::Colors {
class Color;
}

namespace Ui {
class RecolorPanel;
}

namespace Linea {

namespace Props {
class Binder;
}

namespace UI {

/**
 * Widget for recoloring a selection.
 *
 * Lists the distinct colors used by the selected items (fills, strokes,
 * gradient stops, patterns, markers, masks) and lets the user adjust each
 * one. Changes apply to the document right away — there is no live-preview
 * step. All document work is delegated to the recolor functions in
 * object-colors; the panel only renders the entries and relays user input.
 *
 * Uses a grid layout (see recolor-panel.ui).
 */
class RecolorPanel : public QWidget {
    Q_OBJECT

public:
    explicit RecolorPanel(QWidget* parent = nullptr);
    ~RecolorPanel() override;

    /// Declarative binding: tracks selection/style changes to rebuild the
    /// color list and shows the panel only when the selection offers
    /// any colors.
    void bind(Props::Binder& binder);

private:
    /// Re-render the list for the current selection state. While a color
    /// popup is open the rebuild is deferred to the last popup's close.
    void rebuild();
    /// The single ground truth for panel visibility.
    bool supportsRecolor() const;
    /// Collapsed: header only; no collection, no rows.
    void rebuildCollapsed();
    /// Expanded: recollect (preserving color baselines), show if 2+ colors,
    /// populate rows.
    void rebuildExpanded();
    /// Recollect the selection's colors into _colors, keeping baselines.
    void refreshColors();
    void clearRows();
    void addColorRow(int row, const Inkscape::RecolorEntry& entry);
    void applyColor(const Inkscape::PaintKey& key, const Linea::FlatColor& paint);
    void resetColors();
    /// Show/hide Reset per whether any color differs from its baseline.
    void updateResetButton();

    std::unique_ptr<Ui::RecolorPanel> _ui;
    SPDesktop* _desktop = nullptr;
    Inkscape::ObjectColorSet _colors;
    OperationBlocker _update;
    int _openPopups = 0;
    bool _rebuildPending = false;
};

} // namespace UI
} // namespace Linea

#endif // LINEA_UI_RECOLOR_PANEL_H
