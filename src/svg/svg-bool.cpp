// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Authors:
 *   Martin Owens <doctormo@geek-2.com>
 *
 * Copyright (C) 2021 Martin Owens
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "svg/svg-bool.h"

#include <cstring>
#include <string>
#include <glib.h>

/**
 * This boolean is not an SVG specification type, but it is something
 * Inkscape uses for many of it's internal values.
 */
SVGBool::SVGBool(bool default_value)
    : _default(default_value) {}

bool SVGBool::read(const gchar* str) {
    if (!str) return false;

    _is_set = true;
    _value = !g_ascii_strcasecmp(str, "true") || !g_ascii_strcasecmp(str, "yes") || !g_ascii_strcasecmp(str, "y") ||
             (atoi(str) != 0);

    return true;
}

void SVGBool::unset() {
    _is_set = false;
}

void SVGBool::readOrUnset(const gchar* str) {
    if (!read(str)) {
        unset();
    }
}
