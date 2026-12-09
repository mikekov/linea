#include "grid-chemistry.h"

#include <algorithm>
#include <cmath>

#include "document-undo.h"
#include "document.h"
#include "object/sp-grid.h"

namespace Inkscape {

void change_grid_type(SPGrid* grid, GridType type) {
    if (!grid || !grid->document || grid->getType() == type) return;
    grid->setType(type);
    DocumentUndo::done(grid->document, RC_("Undo", "Change grid type"), "");
}

void change_perspective_grid_parameter(SPGrid* grid, PerspectiveGridParameter parameter, double value) {
    if (!grid || !grid->document || grid->getType() != GridType::PERSPECTIVE || !std::isfinite(value)) return;

    using Parameter = PerspectiveGridParameter;
    auto perspective = grid->getPerspective();
    const auto coordinate = static_cast<unsigned>(parameter);
    if (coordinate < 6) {
        const auto point = Geom::Point(value, value) * grid->document->getDocumentScale().inverse();
        perspective.vanishing_points[coordinate / 2][coordinate % 2] = std::clamp(point[coordinate % 2], -1e9, 1e9);
    } else {
        switch (parameter) {
            case Parameter::POINTS:
                perspective.points = static_cast<int>(std::clamp(std::round(value), 1.0, 3.0));
                break;
            case Parameter::HORIZON_ANGLE:
                perspective.angle = Geom::rad_from_deg(std::fmod(value, 360.0));
                break;
            case Parameter::ANGULAR_DIVISIONS:
                perspective.angular_divisions = static_cast<int>(std::clamp(std::round(value), 4.0, 180.0));
                break;
            default:
                return;
        }
    }
    if (perspective == grid->getPerspective()) return;

    grid->setPerspective(perspective);
    DocumentUndo::done(grid->document, RC_("Undo", "Change perspective grid"), "");
}

} // namespace Inkscape
