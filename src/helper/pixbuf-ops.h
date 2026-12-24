// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef LINEA_HELPER_PIXBUF_OPS_H
#define LINEA_HELPER_PIXBUF_OPS_H

/*
 * Helpers for SPItem -> gdk_pixbuf related stuff
 *
 * Authors:
 *   John Cliff <simarilius@yahoo.com>
 *
 * Copyright (C) 2008 John Cliff
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include <cstdint>
#include <vector>
#include <2geom/forward.h>

#include "display/drawing-item.h"

class SPDocument;
class SPItem;
namespace Linea {
class Pixbuf;
}

Linea::Pixbuf* sp_generate_internal_bitmap(SPDocument* document, const Geom::Rect& area, double dpi,
                                              std::vector<const SPItem*> items = {}, bool set_opaque = false,
                                              const uint32_t* checkerboard_color = nullptr, double device_scale = 1.0,
                                              std::optional<Linea::Antialiasing> antialias = {});
#endif // LINEA_HELPER_PIXBUF_OPS_H
