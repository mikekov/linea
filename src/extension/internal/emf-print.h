// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * @brief Enhanced Metafile printing - implementation
 */
/* Authors:
 *   Ulf Erikson <ulferikson@users.sf.net>
 *   David Mathog
 *
 * Copyright (C) 2006-2008 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */
#ifndef SEEN_INKSCAPE_EXTENSION_INTERNAL_EMF_PRINT_H
#define SEEN_INKSCAPE_EXTENSION_INTERNAL_EMF_PRINT_H

#include <libuemf/uemf.h>

#include "extension/internal/metafile-print.h"

class SPItem;

namespace Inkscape {
namespace Extension {
namespace Internal {

class PrintEmf : public PrintMetafile {
    uint32_t hbrush, hbrushOld, hpen;

    unsigned int print_pathv(const Geom::PathVector& pathv, const Geom::Affine& transform);
    bool print_simple_shape(const Geom::PathVector& pathv, const Geom::Affine& transform);

public:
    PrintEmf();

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
    static void smuggle_adxkyrtl_out(const char* string, uint32_t** adx, double* ky, int* rtl, int* ndx, float scale);

    void do_clip_if_present(const SPStyle* style);
    Geom::PathVector merge_PathVector_with_group(const Geom::PathVector& combined_pathvector, const SPItem* item,
                                                 const Geom::Affine& transform);
    Geom::PathVector merge_PathVector_with_shape(const Geom::PathVector& combined_pathvector, const SPItem* item,
                                                 const Geom::Affine& transform);
    unsigned int draw_pathv_to_EMF(const Geom::PathVector& pathv, const Geom::Affine& transform);
    Geom::Path pathv_to_simple_polygon(const Geom::PathVector& pathv, int* vertices);
    Geom::Path pathv_to_rect(const Geom::PathVector& pathv, bool* is_rect, double* angle);
    Geom::Point get_pathrect_corner(Geom::Path pathRect, double angle, int corner);
    U_TRIVERTEX make_trivertex(Geom::Point Pt, U_COLORREF uc);
    int vector_rect_alignment(double angle, Geom::Point vtest);
    int create_brush(const SPStyle* style, PU_COLORREF fcolor) override;
    void destroy_brush() override;
    int create_pen(const SPStyle* style, const Geom::Affine& transform) override;
    void destroy_pen() override;
};

} /* namespace Internal */
} /* namespace Extension */
} /* namespace Inkscape */

#endif /* __INKSCAPE_EXTENSION_INTERNAL_PRINT_EMF_H__ */
