// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * Feature-support predicates: whether a given feature is enabled, supported
 * or active in the current editing context. These drive visibility and
 * enablement of feature controls (toolbar buttons, menu items, panels).
 *
 * Today a Selection is the only input these checks need — the desktop,
 * document and preferences are all reachable through it — but that is an
 * implementation detail, not part of the contract.
 */

#ifndef LINEA_FEATURE_SUPPORT_H
#define LINEA_FEATURE_SUPPORT_H

namespace Inkscape {
class LayerManager;
class Selection;
} // namespace Inkscape

namespace Linea {

namespace Props {
class Binder;
struct SelectionState;
} // namespace Props

/** The shape builder can work here: two or more items are selected (the
 * builder extracts pathvectors, so any shape-like item — including
 * groups — contributes). */
bool shapeBuilderSupported(Inkscape::Selection* sel);

/** The shape-builder tool is the active tool. Drives the toolbar's
 * cancel-shape-builder button. */
bool shapeBuilderActive(const Props::SelectionState& state);

/** Boolean path operations (union, difference, ...) apply: at least two
 * shape-like items are selected. Canonical rule — shared by the appearance
 * panel's path-operations section. */
bool pathOperationsSupported(const Props::SelectionState& state);

/** Single-item path operations (union/flatten of subpaths, break apart,
 * simplify, offsets, ...) apply: exactly one selected item, and it yields
 * a curve with at least one subpath (same extraction the bool ops use). */
bool singlePathOperationsSupported(Inkscape::Selection* sel);

/** Convenience overload reading the binder's current state. */
bool pathOperationsSupported(Props::Binder* binder);

/** Clip/mask operations (set, inverse, release, clip group) apply: at least
 * two items are selected — the topmost becomes the mask or clipping path. */
// TODO: This is not accurate - release doesn't need two items, it needs a *specific* item
bool maskOperationsSupported(const Props::SelectionState& state);

/** Editing is taking place inside a group: the layer manager's current
 * layer is a plain (non-layer) group. Single source of truth for the
 * isolation state — drives both the translucency effect
 * (SPDesktop::updateTranslucencyGroups) and the toolbar's exit button. */
bool groupIsolationActive(Inkscape::LayerManager& layer_manager);

} // namespace Linea

#endif // LINEA_FEATURE_SUPPORT_H
