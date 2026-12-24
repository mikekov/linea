// SPDX-License-Identifier: GPL-2.0-or-later
/** \file
 * SVG <feTile> implementation.
 */
/*
 * Authors:
 *   hugo Rodrigues <haa.rodrigues@gmail.com>
 *
 * Copyright (C) 2006 Hugo Rodrigues
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "tile.h"

#include "display/nr-filter-tile.h" // for FilterTile

namespace Linea {
class DrawingItem;
namespace Filters {
class FilterPrimitive;
} // namespace Filters
} // namespace Linea

std::unique_ptr<Linea::Filters::FilterPrimitive> SPFeTile::build_renderer(Linea::DrawingItem*) const {
    auto tile = std::make_unique<Linea::Filters::FilterTile>();
    build_renderer_common(tile.get());
    return tile;
}
