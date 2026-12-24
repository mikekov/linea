// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * This code abstracts the libwpg interfaces into the Inkscape
 * input extension interface.
 *
 *  This file came from libwpg as a source, their utility wpg2svg
 *  specifically.  It has been modified to work as an Inkscape extension.
 *  The Inkscape extension code is covered by this copyright, but the
 *  rest is covered by the one below.
 */
/* Authors:
 *   Fridrich Strba (fridrich.strba@bluewin.ch)
 *
 * Copyright (C) 2012 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef LINEA_EXTENSION_INTERNAL_CDRINPUT_H
#define LINEA_EXTENSION_INTERNAL_CDRINPUT_H

#include "extension/implementation/implementation.h"

namespace Linea::Extension::Internal {

class CdrInput : public Linea::Extension::Implementation::Implementation {
public:
    std::unique_ptr<SPDocument> open(Linea::Extension::Input* mod, const char* uri, bool is_importing) override;
    static void init();
};

} // namespace Linea::Extension::Internal

#endif // LINEA_EXTENSION_INTERNAL_CDRINPUT_H
