// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Inkscape::Util::ptr_shared<T> - like T const *, but stronger.
 * Used to hold c-style strings for objects that are managed by the gc.
 *
 * Authors:
 *   MenTaLguY <mental@rydia.net>
 *
 * Copyright (C) 2006 MenTaLguY
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef SEEN_INKSCAPE_UTIL_SHARE_H
#define SEEN_INKSCAPE_UTIL_SHARE_H

#include <cstddef>
#include <cstring>

#include "inkgc/gc-core.h"

namespace Inkscape {
namespace Util {

class ptr_shared {
public:
    ptr_shared()
        : _string(nullptr) {}
    ptr_shared(const ptr_shared& other) = default;

    operator const char*() const { return _string; }
    operator bool() const { return _string; }

    const char* pointer() const { return _string; }
    const char& operator [] (int i) const { return _string[i]; }

    ptr_shared operator + (int i) const { return share_unsafe(_string + i); }
    ptr_shared operator - (int i) const { return share_unsafe(_string - i); }
    // WARNING: No bounds checking in += and -= functions. Moving the pointer
    // past the end of the string and then back could probably cause the garbage
    // collector to deallocate the string inbetween, as there's temporary no
    // valid reference pointing into the allocated space.
    ptr_shared& operator += (int i) {
        _string += i;
        return *this;
    }
    ptr_shared& operator -= (int i) {
        _string -= i;
        return *this;
    }
    std::ptrdiff_t operator - (const ptr_shared& other) { return _string - other._string; }

    ptr_shared& operator = (const ptr_shared& other) = default;

    bool operator == (const ptr_shared& other) const { return _string == other._string; }
    bool operator != (const ptr_shared& other) const { return _string != other._string; }
    bool operator > (const ptr_shared& other) const { return _string > other._string; }
    bool operator < (const ptr_shared& other) const { return _string < other._string; }

    friend ptr_shared share_unsafe(const char* string);

private:
    ptr_shared(const char* string)
        : _string(string) {}
    static ptr_shared share_unsafe(const char* string) { return ptr_shared(string); }

    // This class (and code using it) assumes that it never has to free this
    // pointer, and that the memory it points to will not be freed as long as a
    // ptr_shared pointing to it exists.
    const char* _string;
};

ptr_shared share_string(const char* string);
ptr_shared share_string(const char* string, std::size_t length);

inline ptr_shared share_unsafe(const char* string) {
    return ptr_shared::share_unsafe(string);
}

// TODO: Do we need this function?
inline ptr_shared share_static_string(const char* string) {
    return share_unsafe(string);
}

} // namespace Util
} // namespace Inkscape

#endif
