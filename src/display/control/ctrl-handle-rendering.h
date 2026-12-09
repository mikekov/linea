// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef INKSCAPE_DISPLAY_CONTROL_CTRL_HANDLE_RENDERING_H
#define INKSCAPE_DISPLAY_CONTROL_CTRL_HANDLE_RENDERING_H
/**
 * Control handle rendering/caching.
 */
/*
 * Authors:
 *   Sanidhya Singh
 *
 * Copyright (C) 2023 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include <compare>
#include <cstdint>
#include <memory>

#include "canvas-item-enums.h"

namespace Cairo {
class ImageSurface;
}

namespace Inkscape::Handles {

struct RenderParams {
    CanvasItemCtrlShape shape;
    uint32_t fill;
    uint32_t stroke;
    uint32_t outline;
    float stroke_width;
    float outline_width;
    float size;
    double angle;
    double device_scale;
    int size_parity; // -1 - disabled, 0, 1 desired parity in physical pixels

    auto operator <=> (const RenderParams&) const = default;
};

std::shared_ptr<const Cairo::ImageSurface> draw(const RenderParams& params);

} // namespace Inkscape::Handles

template <>
struct std::hash<Inkscape::Handles::RenderParams> {
    size_t operator () (const Inkscape::Handles::RenderParams& tuple) const;
};

#endif // INKSCAPE_DISPLAY_CONTROL_CTRL_HANDLE_RENDERING_H
