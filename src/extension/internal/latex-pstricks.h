// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef __LINEA_EXTENSION_INTERNAL_PRINT_LATEX_H__
#define __LINEA_EXTENSION_INTERNAL_PRINT_LATEX_H__

/*
 * LaTeX Printing
 *
 * Author:
 *  Michael Forbes <miforbes@mbhs.edu>
 *
 * Copyright (C) 2004 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include <stack>
#include <2geom/2geom.h>

#include "extension/extension.h"
#include "extension/implementation/implementation.h"
#include "svg/stringstream.h"

namespace Linea {
namespace Extension {
namespace Internal {

class PrintLatex : public Linea::Extension::Implementation::Implementation {
    float _width;
    float _height;
    FILE* _stream;

    std::stack<Geom::Affine> m_tr_stack;

    void print_pathvector(SVGOStringStream& os, const Geom::PathVector& pathv_in, const Geom::Affine& /*transform*/);
    void print_2geomcurve(SVGOStringStream& os, const Geom::Curve& c);

public:
    PrintLatex();
    ~PrintLatex() override;

    /* Print functions */
    unsigned int setup(Linea::Extension::Print* module) override;

    unsigned int begin(Linea::Extension::Print* module, SPDocument* doc) override;
    unsigned int finish(Linea::Extension::Print* module) override;

    /* Rendering methods */
    unsigned int bind(Linea::Extension::Print* module, const Geom::Affine& transform, float opacity) override;
    unsigned int release(Linea::Extension::Print* module) override;

    unsigned int fill(Linea::Extension::Print* module, const Geom::PathVector& pathv, const Geom::Affine& ctm,
                      const SPStyle* style, const Geom::OptRect& pbox, const Geom::OptRect& dbox,
                      const Geom::OptRect& bbox) override;
    unsigned int stroke(Linea::Extension::Print* module, const Geom::PathVector& pathv, const Geom::Affine& ctm,
                        const SPStyle* style, const Geom::OptRect& pbox, const Geom::OptRect& dbox,
                        const Geom::OptRect& bbox) override;
    bool textToPath(Linea::Extension::Print* ext) override;

    static void init();
};

} /* namespace Internal */
} /* namespace Extension */
} /* namespace Linea */

#endif /* __INKSCAPE_EXTENSION_INTERNAL_PRINT_LATEX */
