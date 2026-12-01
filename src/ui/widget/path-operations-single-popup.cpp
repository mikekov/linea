// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * PathOperationsSinglePopup implementation.
 */

#include "path-operations-single-popup.h"

#include <QToolButton>

#include "helper/geom-pathstroke.h"
#include "object/sp-flowtext.h"
#include "object/sp-lpe-item.h"
#include "object/sp-path.h"
#include "object/sp-shape.h"
#include "object/sp-text.h"
#include "path/path-util.h"
#include "selection.h"
#include "style.h"
#include "ui_path-operations-single-popup.h"

namespace Linea::UI {

PathOperationsSinglePopup::PathOperationsSinglePopup(QWidget* parent)
    : OperationsPopup(parent)
    , _ui(std::make_unique<Ui::PathOperationsSinglePopup>()) {
    _ui->setupUi(this);
    initTiles();
}

PathOperationsSinglePopup::~PathOperationsSinglePopup() = default;

// Note: It would be better to have actions update themselves based on the selection,
// but efficient update mechanism is not yet in place.
// This function is called once before popup is opened.
void PathOperationsSinglePopup::updateButtons(Inkscape::Selection* sel) {
    auto item = sel ? sel->singleItem() : nullptr;
    auto curve = item ? curve_for_item(item) : std::nullopt;

    const bool isPath = item && is<SPPath>(item);
    const bool isText = item && (is<SPText>(item) || is<SPFlowtext>(item));
    const int subpaths = curve ? static_cast<int>(curve->size()) : 0;
    const auto lpeItem = item ? cast<SPLPEItem>(item) : nullptr;
    const bool hasEffect = lpeItem && lpeItem->hasPathEffect();
    const auto shape = item ? cast<SPShape>(item) : nullptr;
    const bool hasMarkers = shape && shape->hasMarkers();
    const bool hasStroke = item && item->style &&
                           !item->style->stroke.isNone() &&
                           item->style->stroke_width.computed > Geom::EPSILON;
    const bool isConnector = item && item->getAttribute("inkscape:connector-type");

    // Lazy — only computed when the path-split tile is reachable. Reuses the
    // same decomposition the op itself runs: split pays off only when the
    // fill rule separates the compound into more than one component.
    int splitComponents = -1;
    auto splitComponentCount = [&]() {
        if (splitComponents < 0) {
            auto pathv = *curve;
            splitComponents = Inkscape::split_non_intersecting_paths(
                std::move(pathv), to_livarot(item->style->fill_rule.computed)).size();
        }
        return splitComponents;
    };

    for (auto button : findChildren<QToolButton*>()) {
        const auto name = button->property("actionName").toString();
        bool enabled = false;
        if (curve && !curve->empty()) {
            if (name == "path-union" || name == "path-fracture") {
                // merges/fractures the item's own subpaths; on a lone
                // subpath it only converts a non-path object to a path
                enabled = !isPath || subpaths >= 2;
            } else if (name == "path-combine") {
                // a lone path combines into an identical path
                enabled = !isPath;
            } else if (name == "path-break-apart") {
                // only SPPath items are processed, and one subpath
                // yields the same subpath back
                enabled = isPath && subpaths >= 2;
            } else if (name == "path-split") {
                // same SPPath-only processing, but a compound path whose
                // subpaths all nest inside each other resolves to a single
                // component — identical to the input
                enabled = isPath && subpaths >= 2 && splitComponentCount() >= 2;
            } else if (name == "path-flatten") {
                // stroke/marker outlines and LPE flattening still change
                // a single-subpath path
                enabled = !isPath || subpaths >= 2 || hasStroke || hasMarkers || hasEffect;
            } else if (name == "object-to-path") {
                // a plain path passes through untouched; only LPE removal
                // and connector stripping still modify it
                enabled = !isPath || hasEffect || isConnector;
            } else if (name == "object-stroke-to-path") {
                // produces output only with a stroke or markers to outline
                enabled = hasStroke || hasMarkers || isText || hasEffect;
            } else if (name == "path-simplify") {
                // only SPPath items are processed
                enabled = isPath;
            } else {
                enabled = true;
            }
        }
        button->setEnabled(enabled);
    }
}

} // namespace Linea::UI
