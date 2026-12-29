#include "grid-chemistry.h"

#include <algorithm>
#include <cmath>

#include "attributes.h"
#include "document-undo.h"
#include "document.h"
#include "object/sp-grid.h"
#include "util/units.h"
#include "xml/node.h"

namespace Linea {

GridDimensions grid_dimensions_in_px(const SPGrid* grid) {
    if (!grid || !grid->document) return {};
    const auto scale = grid->document->getDocumentScale();
    return {grid->getOrigin() * scale, grid->getSpacing() * scale,
            grid->get_gap() * scale, grid->get_margin() * scale};
}

void change_grid_dimension(SPGrid* grid, SPAttr parameter, double value) {
    if (!grid || !grid->document || !std::isfinite(value)) return;
    const auto scale = grid->document->getDocumentScale();
    switch (parameter) {
        case SPAttr::ORIGINX:
        case SPAttr::SPACINGX:
        case SPAttr::GAP_X:
        case SPAttr::MARGIN_X:
            value /= scale[Geom::X];
            break;
        case SPAttr::ORIGINY:
        case SPAttr::SPACINGY:
        case SPAttr::GAP_Y:
        case SPAttr::MARGIN_Y:
            value /= scale[Geom::Y];
            break;
        case SPAttr::ANGLE_X:
        case SPAttr::ANGLE_Z:
        case SPAttr::MAJOR_LINE_INTERVAL:
            break;
        default:
            return;
    }
    if (!std::isfinite(value)) return;
    grid->getRepr()->setAttributeCssDouble(sp_attribute_name(parameter), value);
    DocumentUndo::done(grid->document, RC_("Undo", "Change grid dimensions"), "");
}

void change_grid_unit(SPGrid* grid, const Util::Unit* unit) {
    if (!grid || !grid->document || !unit || unit->type != Util::UNIT_TYPE_LINEAR ||
        grid->getUnit() == unit) return;
    grid->setUnit(unit->abbr);
    DocumentUndo::done(grid->document, RC_("Undo", "Change grid units"), "");
}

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

} // namespace Linea
