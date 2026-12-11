// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Authors:
 *   Ted Gould <ted@gould.cx>
 *   Abhishek Sharma
 *
 * Copyright (C) 2002-2004 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef INKSCAPE_EXTENSION_PRINT_H__
#define INKSCAPE_EXTENSION_PRINT_H__

#include <2geom/affine.h>
#include <2geom/generic-rect.h>
#include <2geom/pathvector.h>
#include <2geom/point.h>

#include "extension.h"

class SPItem;
class SPStyle;

namespace Inkscape {

class Drawing;
class DrawingItem;

namespace Extension {

class Print : public Extension {
public: /* TODO: These are public for the short term, but this should be fixed */
    SPItem* base;
    Inkscape::Drawing* drawing;
    Inkscape::DrawingItem* root;
    unsigned int dkey;

public:
    Print(Inkscape::XML::Node* in_repr, ImplementationHolder implementation, std::string* base_directory);
    ~Print() override;

    /* FALSE means user hit cancel */
    unsigned int setup();
    unsigned int set_preview();

    unsigned int begin(SPDocument* doc);
    unsigned int finish();

    /* Rendering methods */
    unsigned int bind(const Geom::Affine& transform, float opacity);
    unsigned int release();
    unsigned int comment(const char* comment);
    unsigned int fill(const Geom::PathVector& pathv, const Geom::Affine& ctm, const SPStyle* style,
                      const Geom::OptRect& pbox, const Geom::OptRect& dbox, const Geom::OptRect& bbox);
    unsigned int stroke(const Geom::PathVector& pathv, const Geom::Affine& transform, const SPStyle* style,
                        const Geom::OptRect& pbox, const Geom::OptRect& dbox, const Geom::OptRect& bbox);
    unsigned int image(unsigned char* px, unsigned int w, unsigned int h, unsigned int rs,
                       const Geom::Affine& transform, const SPStyle* style);
    unsigned int text(const char* text, const Geom::Point& p, const SPStyle* style);
    bool textToPath();
    bool fontEmbedded();
};

} // namespace Extension
} // namespace Inkscape
#endif /* INKSCAPE_EXTENSION_PRINT_H__ */
