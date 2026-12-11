// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef EXTENSION_INTERNAL_CAIRO_RENDERER_H_SEEN
#define EXTENSION_INTERNAL_CAIRO_RENDERER_H_SEEN

/** \file
 * Declaration of CairoRenderer, a class used for rendering via a CairoRenderContext.
 */
/*
 * Authors:
 * 	   Miklos Erdelyi <erdelyim@gmail.com>
 *   Abhishek Sharma
 *
 * Copyright (C) 2006 Miklos Erdelyi
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include <set>
#include <string>

#include "extension/extension.h"

// #include "libnrtype/font-instance.h"
#include <cairo.h>

class SPItem;
class SPClipPath;
class SPMask;
class SPHatchPath;
class SPPage;

namespace Inkscape {
namespace Extension {
namespace Internal {

class CairoRenderer;
class CairoRenderContext;

class CairoRenderer {
public:
    CairoRenderer();
    ~CairoRenderer();

    CairoRenderContext createContext();

    void applyClipPath(CairoRenderContext* ctx, const SPClipPath* cp);
    void applyMask(CairoRenderContext* ctx, const SPMask* mask);

    /** Initializes the CairoRenderContext according to the specified
    SPDocument. A set*Target function can only be called on the context
    before setupDocument. */
    bool setupDocument(CairoRenderContext* ctx, SPDocument* doc, const SPItem* base = nullptr);

    /** Traverses the object tree and invokes the render methods. */
    void renderItem(CairoRenderContext* ctx, const SPItem* item, const SPItem* origin = nullptr,
                    const SPPage* page = nullptr);
    void renderHatchPath(CairoRenderContext* ctx, const SPHatchPath& hatchPath, unsigned key);
    bool renderPages(CairoRenderContext* ctx, SPDocument* doc, bool stretch_to_fit);
    bool renderPage(CairoRenderContext* ctx, SPDocument* doc, const SPPage* page, bool stretch_to_fit);

private:
    /** Decide whether the given item should be rendered as a bitmap. */
    static bool _shouldRasterize(CairoRenderContext* ctx, const SPItem* item);

    /** Render a single item in a fully set up context. */
    static void _doRender(const SPItem* item, CairoRenderContext* ctx, const SPItem* origin = nullptr,
                          const SPPage* page = nullptr);
};

// FIXME: this should be a static method of CairoRenderer
void calculatePreserveAspectRatio(unsigned int aspect_align, unsigned int aspect_clip, double vp_width,
                                  double vp_height, double* x, double* y, double* width, double* height);

} /* namespace Internal */
} /* namespace Extension */
} /* namespace Inkscape */

#endif /* !EXTENSION_INTERNAL_CAIRO_RENDERER_H_SEEN */
