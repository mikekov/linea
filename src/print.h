// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * TODO: insert short description here
 *//*
 * Authors: see git history
 *
 * Copyright (C) 2018 Authors
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */
#ifndef PRINT_H_INKSCAPE
#define PRINT_H_INKSCAPE

/** \file
 * Frontend to printing
 */
/*
 * Author:
 *   Lauris Kaplinski <lauris@kaplinski.com>
 *
 * This code is in public domain
 */

#include <2geom/forward.h>

namespace Gtk {
class Window;
}

class SPDocument;
class SPItem;
class SPStyle;

namespace Inkscape {
namespace Extension {

class Print;

} // namespace Extension
} // namespace Inkscape

struct SPPrintContext {
    Inkscape::Extension::Print* module;
    SPItem* context_item = nullptr;

    unsigned int bind(const Geom::Affine& transform, float opacity);
    unsigned int release();
    unsigned int fill(const Geom::PathVector& pathv, const Geom::Affine& ctm, const SPStyle* style,
                      const Geom::OptRect& pbox, const Geom::OptRect& dbox, const Geom::OptRect& bbox);
    unsigned int stroke(const Geom::PathVector& pathv, const Geom::Affine& ctm, const SPStyle* style,
                        const Geom::OptRect& pbox, const Geom::OptRect& dbox, const Geom::OptRect& bbox);

    unsigned int image_R8G8B8A8_N(unsigned char* px, unsigned int w, unsigned int h, unsigned int rs,
                                  const Geom::Affine& transform, const SPStyle* style);

    unsigned int text(const char* text, Geom::Point p, const SPStyle* style);

    void get_param(char* name, bool* value);
};

/* UI */
void sp_print_document(Gtk::Window& parentWindow, SPDocument* doc);
void sp_print_document_to_file(SPDocument* doc, const char* filename);

#endif /* !PRINT_H_INKSCAPE */
