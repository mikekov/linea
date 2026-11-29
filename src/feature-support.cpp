// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * Feature-support predicates: whether a given feature is enabled, supported
 * or active in the current editing context.
 */

#include "feature-support.h"

#include "layer-manager.h"
#include "object/sp-item-group.h"
#include "path/path-util.h"
#include "props/binder.h"
#include "props/selection-state.h"
#include "selection.h"

namespace Linea {

bool shapeBuilderSupported(Inkscape::Selection* sel) {
    // The builder mosaics the whole selection into pathvectors (recursively,
    // groups included), so it needs at least two inputs to combine.
    return sel && sel->size() >= 2;
}

bool shapeBuilderActive(const Props::SelectionState& state) {
    return state.element.count.activeTool == TOOLS_BOOLEANS;
}

bool pathOperationsSupported(const Props::SelectionState& state) {
    const auto& c = state.element.count;
    // Path ops are an alternative to the shape-builder tool — unsupported
    // while it is the active tool.
    if (shapeBuilderActive(state)) return false;

    return c.paths + c.rectangles + c.ellipses + c.stars + c.polygon_paths + c.lines + c.textual >= 2;
}

bool singlePathOperationsSupported(Inkscape::Selection* sel) {
    // Mirror _pathBoolOp's operand extraction: the item must yield a curve
    // (curve_for_item handles shapes, text and flowed text and returns
    // nullopt for anything else — images, groups, pages), and the curve
    // must contain at least one subpath for the ops to act on.
    auto item = sel ? sel->singleItem() : nullptr;
    if (!item) return false;
    auto curve = curve_for_item(item);
    return curve.has_value() && !curve->empty();
}

bool maskOperationsSupported(const Props::SelectionState& state) {
    const auto& c = state.element.count;
    // Same rule as path ops — the shape-builder tool owns the extra slot.
    if (shapeBuilderActive(state)) return false;

    // The topmost selection entry becomes the mask/clipping path — need a
    // source plus at least one target item.
    return c.items >= 2;
}

bool pathOperationsSupported(Props::Binder* binder) {
    const auto* state = binder ? binder->currentState() : nullptr;
    return state && pathOperationsSupported(*state);
}

bool groupIsolationActive(Inkscape::LayerManager& layer_manager) {
    // Single source of truth for "the user is editing inside a group":
    // currentLayer is a plain (non-layer) group. Drives both the
    // translucency effect and the toolbar's exit-isolation button.
    auto layer = layer_manager.currentLayer();
    // currentLayer() is the root group when not inside anything — root is
    // a non-layer group too, so it must be excluded explicitly.
    return layer && !layer->isLayer() && !layer_manager.isRoot();
}

} // namespace Linea
