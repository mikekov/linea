// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Inkscape::Util::format - g_strdup_printf wrapper producing shared strings
 *
 * Authors:
 *   MenTaLguY <mental@rydia.net>
 *
 * Copyright (C) 2006 MenTaLguY
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef SEEN_INKSCAPE_UTIL_FORMAT_H
#define SEEN_INKSCAPE_UTIL_FORMAT_H

#include <cstdarg>
#include <glib.h>

#include "util/share.h"

namespace Inkscape {

namespace Util {

inline ptr_shared vformat(const char* format, va_list args) {
    char* temp = g_strdup_vprintf(format, args);
    ptr_shared result = share_string(temp);
    g_free(temp);
    return result;
}

// needed since G_GNUC_PRINTF can only be used on a declaration
ptr_shared format(const char* format, ...) G_GNUC_PRINTF(1, 2);
inline ptr_shared format(const char* format, ...) {
    va_list args;

    va_start(args, format);
    ptr_shared result = vformat(format, args);
    va_end(args);

    return result;
}

} // namespace Util

} // namespace Inkscape

#endif
