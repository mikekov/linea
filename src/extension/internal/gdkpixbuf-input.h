// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * TODO: insert short description here
 *//*
 * Authors: see git history
 *
 * Copyright (C) 2018 Authors
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */
#ifndef LINEA_EXTENSION_INTERNAL_GDKPIXBUF_INPUT_H
#define LINEA_EXTENSION_INTERNAL_GDKPIXBUF_INPUT_H

#include "extension/implementation/implementation.h"

namespace Linea::Extension::Internal {

class GdkpixbufInput : public Linea::Extension::Implementation::Implementation {
public:
    std::unique_ptr<SPDocument> open(Linea::Extension::Input* mod, const char* uri, bool is_importing) override;
    static void init();
};

} // namespace Linea::Extension::Internal

#endif /* LINEA_EXTENSION_INTERNAL_GDKPIXBUF_INPUT_H */
