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

#include "debug/demangle.h"

#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <boost/core/demangle.hpp>

namespace Inkscape {

namespace Debug {

namespace {

struct string_less_than {
    bool operator () (const char* a, const char* b) const { return (strcmp(a, b) < 0); }
};

typedef std::map<const char*, std::shared_ptr<std::string>, string_less_than> MangleCache;
MangleCache mangle_cache;

} // namespace

std::shared_ptr<std::string> demangle(const char* name) {
    MangleCache::iterator found = mangle_cache.find(name);
    if (found != mangle_cache.end()) {
        return (*found).second;
    }

    std::string result = boost::core::demangle(name);
    return mangle_cache[name] = std::make_shared<std::string>(result);
}

} // namespace Debug

} // namespace Inkscape
