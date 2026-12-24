// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Output an SVG to a PDF using capypdf
 *
 * Authors:
 *   Martin Owens <doctormo@geek-2.com?
 *
 * Copyright (C) 2024 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef EXTENSION_INTERNAL_PDFOUTPUT_H
#define EXTENSION_INTERNAL_PDFOUTPUT_H

#include "extension/implementation/implementation.h"

namespace Linea::Extension::Internal {

class PdfOutput : public Linea::Extension::Implementation::Implementation {
public:
    bool check(Linea::Extension::Extension* module) override;
    void save(Linea::Extension::Output* mod, SPDocument* doc, const char* filename) override;
    static void init();
};

} // namespace Linea::Extension::Internal

#endif /* !EXTENSION_INTERNAL_PDFOUTPUT_H */
