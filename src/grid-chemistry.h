#ifndef LINEA_GRID_CHEMISTRY_H
#define LINEA_GRID_CHEMISTRY_H

#include <2geom/point.h>

class SPGrid;
enum class GridType;
enum class SPAttr;

namespace Linea::Util {
class Unit;
}

namespace Linea {

enum class PerspectiveGridParameter;

struct GridDimensions {
    Geom::Point origin;
    Geom::Point spacing;
    Geom::Point gap;
    Geom::Point margin;
};

GridDimensions grid_dimensions_in_px(const SPGrid* grid);
void change_grid_dimension(SPGrid* grid, SPAttr parameter, double value);
void change_grid_unit(SPGrid* grid, const Util::Unit* unit);
void change_grid_type(SPGrid* grid, GridType type);
void change_perspective_grid_parameter(SPGrid* grid, PerspectiveGridParameter parameter, double value);

} // namespace Linea

#endif
