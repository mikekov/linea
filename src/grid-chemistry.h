#ifndef INKSCAPE_GRID_CHEMISTRY_H
#define INKSCAPE_GRID_CHEMISTRY_H

class SPGrid;
enum class GridType;

namespace Inkscape {

enum class PerspectiveGridParameter;

void change_grid_type(SPGrid* grid, GridType type);
void change_perspective_grid_parameter(SPGrid* grid, PerspectiveGridParameter parameter, double value);

} // namespace Inkscape

#endif
