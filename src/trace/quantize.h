// SPDX-License-Identifier: GPL-2.0-or-later
/*
 *  Quantization for Inkscape
 *
 * Authors:
 *   Stéphane Gimenez <dev@gim.name>
 *
 * Copyright (C) 2006 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */
#ifndef LINEA_TRACE_QUANTIZE_H
#define LINEA_TRACE_QUANTIZE_H

#include "imagemap.h"

namespace Linea {
namespace Trace {

/**
 * Quantize an RGB image to a reduced number of colors.
 */
IndexedMap rgbMapQuantize(const RgbMap& rgbmap, int nrColors);

} // namespace Trace
} // namespace Linea

#endif // LINEA_TRACE_QUANTIZE_H
