// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Extremely basic gadget for re-using textures, since texture creation turns out to be quite expensive.
 * Copyright (C) 2022 PBS <pbs3141@gmail.com>
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef LINEA_UI_WIDGET_CANVAS_TEXTURECACHE_H
#define LINEA_UI_WIDGET_CANVAS_TEXTURECACHE_H

#include "texture.h"

namespace Linea::UI::Widget {

class TextureCache {
public:
    virtual ~TextureCache() = default;

    static std::unique_ptr<TextureCache> create();

    /**
     * Request a texture of at least the given dimensions.
     * The texture is bound to GL_TEXTURE_2D.
     */
    virtual Texture request(const Geom::IntPoint& dimensions) = 0;

    /**
     * Return a no-longer used texture to the pool.
     */
    virtual void finish(Texture tex) = 0;
};

} // namespace Linea::UI::Widget

#endif // LINEA_UI_WIDGET_CANVAS_TEXTURECACHE_H
