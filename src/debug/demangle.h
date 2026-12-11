// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Inkscape::Debug::demangle - demangle C++ symbol names
 *
 * Authors:
 *   MenTaLguY <mental@rydia.net>
 *
 * Copyright (C) 2006 MenTaLguY
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef SEEN_INKSCAPE_DEBUG_DEMANGLE_H
#define SEEN_INKSCAPE_DEBUG_DEMANGLE_H

#include <memory>
#include <string>

namespace Inkscape {

namespace Debug {

std::shared_ptr<std::string> demangle(const char* name);

}

} // namespace Inkscape

#endif
