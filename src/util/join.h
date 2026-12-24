// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Join lists of elements, while respecting internationalization.
 *
 * Authors:
 * Copyright (C) 2026 Michael Terry
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef LINEA_UTIL_JOIN_H
#define LINEA_UTIL_JOIN_H

#include <set>
#include <glibmm/ustring.h>

namespace Linea {
namespace Util {

Glib::ustring join_with_separator(const std::set<Glib::ustring>& items);

} // namespace Util
} // namespace Linea

#endif // define LINEA_UTIL_JOIN_H
