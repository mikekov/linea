// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * Resolution of semantic item highlights to concrete colors.
 *
 * SPItem stores a semantic ItemHighlight tag; this module maps it to a
 * concrete color for the current color scheme (light/dark).
 */

#ifndef LINEA_UI_HIGHLIGHT_COLORS_H
#define LINEA_UI_HIGHLIGHT_COLORS_H

#include <functional>
#include <vector>
#include <QColor>
#include <QIcon>
#include <QWidget>
#include "colors/color.h"
#include "object/sp-item.h"

class QMenu;
class QToolButton;
class QWidgetAction;
class SPDocument;

namespace Linea::UI {

struct HighlightColorEntry {
    ItemHighlight tag;
    const char* label;   // translated at use site
    Inkscape::Colors::Color light;
    Inkscape::Colors::Color dark;
};

/// Convert an Inkscape color (RGBA convention) to QColor.
inline QColor toQColor(const Inkscape::Colors::Color& c) {
    return QColor::fromRgba(static_cast<QRgb>(c.toARGB()));
}

/// The fixed list of selectable highlight colors (Finder-style tags).
const std::vector<HighlightColorEntry>& highlightColorEntries();

/// Concrete color for a semantic highlight in the given color scheme.
Inkscape::Colors::Color highlightColor(ItemHighlight tag, bool dark);

/// The effective highlight color of @item, resolved for the current color
/// scheme (inherited through SPItem::highlightColor()). Returns @fallback
/// when the item has no highlight assigned.
Inkscape::Colors::Color effectiveHighlightColor(SPItem const* item, const Inkscape::Colors::Color& fallback);

/// Finder-style color dot icon for a semantic highlight: a filled circle,
/// with a checkmark when @current marks the active tag.
QIcon highlightDotIcon(ItemHighlight tag, bool dark, bool current = false);

/**
 * A row of semantic color-dot buttons for assigning a highlight color.
 * Clicking the active tag clears the highlight; the change is wrapped in an
 * undo step. Retarget with setTarget() as the edited item changes; the row
 * disables itself when no target is set.
 */
class HighlightColorRow : public QWidget {
public:
    explicit HighlightColorRow(QWidget* parent = nullptr);

    void setTarget(SPItem* item, SPDocument* document);

    /// Optional callback invoked after a tag is picked (e.g. to close a menu).
    void setOnPicked(std::function<void()> onPicked) { _onPicked = std::move(onPicked); }

private:
    void refresh();
    void pick(ItemHighlight tag);
    void clear();

    std::vector<QToolButton*> _buttons;
    QToolButton* _clearButton = nullptr;
    SPItem* _target = nullptr;
    SPDocument* _document = nullptr;
    std::function<void()> _onPicked;
};

/// Row of semantic color dots (as a QWidgetAction) for assigning a highlight
/// to @target. Clicking the active tag clears the highlight; the change is
/// wrapped in an undo step and closes the menu.
QWidgetAction* makeHighlightColorAction(QMenu* menu, SPItem* target, SPDocument* document);

} // namespace Linea::UI

#endif // LINEA_UI_HIGHLIGHT_COLORS_H
