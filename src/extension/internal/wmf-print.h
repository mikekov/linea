// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * @brief Windows Metafile printing - implementation
 */
/* Author:
 *   Ulf Erikson <ulferikson@users.sf.net>
 *
 * Copyright (C) 2006-2008 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */
#ifndef SEEN_INKSCAPE_EXTENSION_INTERNAL_WMF_PRINT_H
#define SEEN_INKSCAPE_EXTENSION_INTERNAL_WMF_PRINT_H

#include <libuemf/uwmf.h>

#include "extension/internal/metafile-print.h"

namespace Inkscape {
namespace Extension {
namespace Internal {

class PrintWmf : public PrintMetafile {
    uint32_t hbrush, hpen, hbrush_null, hpen_null;
    uint32_t hmiterlimit; // used to minimize redundant records that set this

    unsigned int print_pathv(const Geom::PathVector& pathv, const Geom::Affine& transform);
    bool print_simple_shape(const Geom::PathVector& pathv, const Geom::Affine& transform);

public:
    PrintWmf();

    /* Print functions */
    unsigned int setup(Inkscape::Extension::Print* module) override;

    unsigned int begin(Inkscape::Extension::Print* module, SPDocument* doc) override;
    unsigned int finish(Inkscape::Extension::Print* module) override;

    /* Rendering methods */
    unsigned int fill(Inkscape::Extension::Print* module, const Geom::PathVector& pathv, const Geom::Affine& ctm,
                      const SPStyle* style, const Geom::OptRect& pbox, const Geom::OptRect& dbox,
                      const Geom::OptRect& bbox) override;
    unsigned int stroke(Inkscape::Extension::Print* module, const Geom::PathVector& pathv, const Geom::Affine& ctm,
                        const SPStyle* style, const Geom::OptRect& pbox, const Geom::OptRect& dbox,
                        const Geom::OptRect& bbox) override;
    unsigned int image(Inkscape::Extension::Print* module, unsigned char* px, unsigned int w, unsigned int h,
                       unsigned int rs, const Geom::Affine& transform, const SPStyle* style) override;
    unsigned int text(Inkscape::Extension::Print* module, const char* text, const Geom::Point& p,
                      const SPStyle* style) override;

    static void init();

protected:
    static void smuggle_adxky_out(const char* string, int16_t** adx, double* ky, int* rtl, int* ndx, float scale);

    int create_brush(const SPStyle* style, PU_COLORREF fcolor) override;
    void destroy_brush() override;
    int create_pen(const SPStyle* style, const Geom::Affine& transform) override;
    void destroy_pen() override;
};

} /* namespace Internal */
} /* namespace Extension */
} /* namespace Inkscape */

#endif // SEEN_INKSCAPE_EXTENSION_INTERNAL_WMF_PRINT_H
