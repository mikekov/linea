// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * TODO: insert short description here
 *//*
 * Authors: see git history
 *
 * Copyright (C) 2018 Authors
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */
/** \file
 * Frontend to printing
 */
/*
 * Author:
 *   Lauris Kaplinski <lauris@kaplinski.com>
 *   Kees Cook <kees@outflux.net>
 *   Jon A. Cruz <jon@joncruz.org>
 *   Abhishek Sharma
 *
 * This code is in public domain
 */

#include "print.h"

#include "display/drawing.h"
#include "document.h"
#include "extension/print.h"
#include "extension/system.h"
#include "object/sp-item.h"
#include "object/sp-root.h"

// #include "ui/dialog/print.h"

unsigned int SPPrintContext::bind(const Geom::Affine& transform, float opacity) {
    return module->bind(transform, opacity);
}

unsigned int SPPrintContext::release() {
    return module->release();
}

unsigned int SPPrintContext::fill(const Geom::PathVector& pathv, const Geom::Affine& ctm, const SPStyle* style,
                                  const Geom::OptRect& pbox, const Geom::OptRect& dbox, const Geom::OptRect& bbox) {
    return module->fill(pathv, ctm, style, pbox, dbox, bbox);
}

unsigned int SPPrintContext::stroke(const Geom::PathVector& pathv, const Geom::Affine& ctm, const SPStyle* style,
                                    const Geom::OptRect& pbox, const Geom::OptRect& dbox, const Geom::OptRect& bbox) {
    return module->stroke(pathv, ctm, style, pbox, dbox, bbox);
}

unsigned int SPPrintContext::image_R8G8B8A8_N(guchar* px, unsigned int w, unsigned int h, unsigned int rs,
                                              const Geom::Affine& transform, const SPStyle* style) {
    return module->image(px, w, h, rs, transform, style);
}

unsigned int SPPrintContext::text(const char* text, Geom::Point p, const SPStyle* style) {
    return module->text(text, p, style);
}

/* UI */

void sp_print_document(Gtk::Window& parentWindow, SPDocument* doc) {
    doc->ensureUpToDate();

    // Build arena
    SPItem* base = doc->getRoot();
    (void)base;

    // QT TODO: GTK print dialog not available in Qt port
    // Inkscape::UI::Dialog::Print printop(doc,base);
    // Gtk::PrintOperation::Result res = printop.run(Gtk::PrintOperation::Action::PRINT_DIALOG, parentWindow);
    // (void)res; // TODO handle this
}

void sp_print_document_to_file(SPDocument* doc, const gchar* filename) {
    doc->ensureUpToDate();

    Inkscape::Extension::Print* mod = Inkscape::Extension::get_print(SP_MODULE_KEY_PRINT_PS);
    SPPrintContext context;
    const gchar* oldconst = mod->get_param_string("destination");
    gchar* oldoutput = g_strdup(oldconst);

    mod->set_param_string("destination", (gchar*)filename);

    /* Start */
    context.module = mod;
    /* fixme: This has to go into module constructor somehow */
    /* Create new drawing */
    mod->base = doc->getRoot();
    Inkscape::Drawing drawing;
    mod->dkey = SPItem::display_key_new(1);
    mod->root = (mod->base)->invoke_show(drawing, mod->dkey, SP_ITEM_SHOW_DISPLAY);
    drawing.setRoot(mod->root);
    /* Print document */
    mod->begin(doc);
    (mod->base)->invoke_print(&context);
    mod->finish();
    /* Release drawing items */
    (mod->base)->invoke_hide(mod->dkey);
    mod->base = nullptr;
    mod->root = nullptr; // should be deleted by invoke_hide
                         /* end */

    mod->set_param_string("destination", oldoutput);
    g_free(oldoutput);
}
