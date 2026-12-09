// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Grid tool: on-canvas editing of perspective grid vanishing points
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "grid-tool.h"

#include <QTimer>
#include <glibmm/i18n.h>

#include "desktop.h"
#include "document-undo.h"
#include "document.h"
#include "message-context.h"
#include "object/sp-grid.h"
#include "object/sp-namedview.h"
#include "page-manager.h"
#include "snap.h"
#include "ui/icon-names.h"
#include "ui/knot/knot.h"
#include "ui/modifiers.h"
#include "ui/widget/events/canvas-event.h"

using Inkscape::DocumentUndo;

namespace Inkscape::UI::Tools {

GridTool::GridTool(SPDesktop* desktop)
    : ToolBase(desktop, "/tools/grid", "select.svg")
    , mod_vp_confine(Modifiers::Modifier::get(Modifiers::Type::GRID_VP_CONFINE))
    , mod_vp_move_horizon(Modifiers::Modifier::get(Modifiers::Type::GRID_VP_MOVE_HORIZON))
    , mod_move_no_snapping(Modifiers::Modifier::get(Modifiers::Type::MOVE_NO_SNAPPING)) {
    _doc_replaced_connection = desktop->connectDocumentReplaced([this](SPDesktop*, SPDocument*) { queueRebuild(); });

    // Deferred update: touching knots inside a grid's modified signal would
    // recurse into the same emission, so queue it for the next event loop
    // pass instead.
    _rebuild_timer = new QTimer();
    _rebuild_timer->setSingleShot(true);
    QObject::connect(_rebuild_timer, &QTimer::timeout, _rebuild_timer, [this] { updateKnots(); });

    updateKnots();
}

GridTool::~GridTool() {
    delete _rebuild_timer;
    for (auto& dragger : _draggers) {
        SPKnot::unref(dragger.knot);
    }
    _draggers.clear();
}

void GridTool::updateKnots() {
    auto document = _desktop->getDocument();
    const auto resources = document ? document->getResourceList("grid") : std::vector<SPObject*>();

    if (resources != _grids) {
        _grids = resources;
        watchGrids();
    }

    // Drop draggers whose grid or vanishing point no longer exists.
    _draggers.erase(std::remove_if(_draggers.begin(), _draggers.end(),
                                   [&](const Dragger& dragger) {
                                       if (!needsDragger(dragger.grid, dragger.axis, resources)) {
                                           SPKnot::unref(dragger.knot);
                                           return true;
                                       }
                                       return false;
                                   }),
                    _draggers.end());

    // Add draggers for vanishing points that don't have one yet.
    for (auto object : resources) {
        auto grid = dynamic_cast<SPGrid*>(object);
        if (!grid || grid->getType() != GridType::PERSPECTIVE || !grid->isVisible()) {
            continue;
        }
        const auto points = std::clamp(grid->getPerspective().points, 1, 3);
        for (int axis = 0; axis < points; ++axis) {
            if (!findDragger(grid, axis)) {
                addDragger(grid, axis);
            }
        }
    }

    refreshPositions();
}

void GridTool::watchGrids() {
    _grid_connections.clear();

    // Watch every grid so that later edits (type, VP count, coordinates,
    // visibility, undo/redo) update the knots; a grid only gets knots
    // while it is a visible perspective grid.
    for (auto object : _grids) {
        auto grid = dynamic_cast<SPGrid*>(object);
        if (!grid) {
            continue;
        }
        _grid_connections.push_back(grid->connectModified([this](SPObject*, unsigned int) {
            if (isDragging()) {
                // Own drag already keeps this knot in sync; avoid touching
                // the knot that is currently being dragged.
                return;
            }
            queueRebuild();
        }));
        _grid_connections.push_back(grid->connectRelease([this](SPObject*) { queueRebuild(); }));
        _grid_connections.push_back(grid->connectDelete([this](SPObject*) { queueRebuild(); }));
    }
}

bool GridTool::needsDragger(SPGrid* grid, int axis, const std::vector<SPObject*>& resources) const {
    if (std::find(resources.begin(), resources.end(), grid) == resources.end()) {
        // Stale pointer from a released/deleted grid — do not dereference.
        return false;
    }
    return grid->getType() == GridType::PERSPECTIVE && grid->isVisible() &&
           axis < std::clamp(grid->getPerspective().points, 1, 3);
}

void GridTool::addDragger(SPGrid* grid, int axis) {
    auto knot = new SPKnot(_desktop, _("Drag to move vanishing point"), CANVAS_ITEM_CTRL_TYPE_ANCHOR,
                           "GridTool:VanishingPoint");
    knot->setAnchor(SP_ANCHOR_CENTER);
    knot->updateCtrl();
    knot->request_signal.connect(sigc::mem_fun(*this, &GridTool::vpKnotRequest));
    knot->moved_signal.connect(sigc::mem_fun(*this, &GridTool::vpKnotMoved));
    knot->ungrabbed_signal.connect(sigc::mem_fun(*this, &GridTool::vpKnotUngrabbed));
    knot->show();
    _draggers.push_back({knot, grid, axis});
}

void GridTool::queueRebuild() {
    _rebuild_timer->start(0);
}

void GridTool::refreshPositions() {
    for (auto& dragger : _draggers) {
        const auto effective = dragger.grid->getEffectivePerspective();
        dragger.knot->moveto(_desktop->doc2dt(effective.vanishing_points[dragger.axis]));
    }
}

GridTool::Dragger* GridTool::findDragger(SPKnot* knot) {
    for (auto& dragger : _draggers) {
        if (dragger.knot == knot) {
            return &dragger;
        }
    }
    return nullptr;
}

GridTool::Dragger* GridTool::findDragger(SPGrid* grid, int axis) {
    for (auto& dragger : _draggers) {
        if (dragger.grid == grid && dragger.axis == axis) {
            return &dragger;
        }
    }
    return nullptr;
}

bool GridTool::isDragging() const {
    return std::any_of(_draggers.begin(), _draggers.end(),
                       [](const auto& dragger) { return dragger.knot->is_grabbed() || dragger.knot->is_dragging(); });
}

Geom::Point GridTool::projectToHorizon(const Dragger& dragger, const Geom::Point& pos_dt) const {
    const auto effective = dragger.grid->getEffectivePerspective();
    const auto anchor_dt = _desktop->doc2dt(effective.vanishing_points[0]);
    auto direction_dt = effective.horizon_direction() * _desktop->doc2dt().withoutTranslation();
    if (direction_dt.length() < 1e-9) {
        return pos_dt;
    }
    direction_dt.normalize();
    return anchor_dt + Geom::dot(pos_dt - anchor_dt, direction_dt) * direction_dt;
}

void GridTool::writeDragger(const Dragger& dragger, const Geom::Point& pos_dt, bool move_horizon) {
    auto document = dragger.grid->document;
    const auto inverse =
        (document->getDocumentScale() * document->getPageManager().getSelectedPageOriginAffine()).inverse();
    const auto point = _desktop->dt2doc(pos_dt) * inverse;

    auto perspective = dragger.grid->getPerspective();
    const auto old = perspective.vanishing_points[dragger.axis];
    const auto next = Geom::Point(std::clamp(point.x(), -1e9, 1e9), std::clamp(point.y(), -1e9, 1e9));

    // Move the horizon partner by the same delta so the horizon keeps its angle.
    if (move_horizon && dragger.axis < 2 && perspective.points >= 2) {
        const int other = 1 - dragger.axis;
        auto partner = perspective.vanishing_points[other] + (next - old);
        partner = Geom::Point(std::clamp(partner.x(), -1e9, 1e9), std::clamp(partner.y(), -1e9, 1e9));
        perspective.vanishing_points[other] = partner;
    }

    perspective.vanishing_points[dragger.axis] = next;
    dragger.grid->setPerspective(perspective);
}

bool GridTool::vpKnotRequest(SPKnot* knot, Geom::Point* point, guint state) {
    auto dragger = findDragger(knot);
    if (!dragger) {
        return false;
    }

    if (mod_vp_confine && mod_vp_confine->active(state)) {
        *point = projectToHorizon(*dragger, *point);
    }

    if (!mod_move_no_snapping || !mod_move_no_snapping->active(state)) {
        auto& m = _desktop->getNamedView()->snap_manager;
        m.setup(_desktop);
        m.freeSnapReturnByRef(*point, Inkscape::SNAPSOURCE_OTHER_HANDLE);
        m.unSetup();
    }

    return false;
}

void GridTool::vpKnotMoved(SPKnot* knot, const Geom::Point& point, guint state) {
    if (auto dragger = findDragger(knot)) {
        const bool move_horizon = mod_vp_move_horizon && mod_vp_move_horizon->active(state);
        writeDragger(*dragger, point, move_horizon);
    }
}

void GridTool::vpKnotUngrabbed(SPKnot* knot, guint /*state*/) {
    auto dragger = findDragger(knot);
    if (!dragger) {
        return;
    }
    writeDragger(*dragger, knot->pos);
    DocumentUndo::done(dragger->grid->document, RC_("Undo", "Move vanishing point"), INKSCAPE_ICON("grid-perspective"));
    refreshPositions();
}

bool GridTool::root_handler(const CanvasEvent& event) {
    updateKnots();
    return ToolBase::root_handler(event);
}

} // namespace Inkscape::UI::Tools
