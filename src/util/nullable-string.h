// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * Provides `NullableString`
 */
/*
 * Copyright (C) 2026 Linea contributors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */
#ifndef SEEN_LINEA_UTIL_NULLABLE_STRING_H
#define SEEN_LINEA_UTIL_NULLABLE_STRING_H

#include <compare>
#include <cstring>
#include <string>
#include <string_view>
#include <glibmm/ustring.h>

#include "const_char_ptr.h"

namespace Linea::Util {

/**
 * Non-owning reference to a 'const char*' that may be absent.
 *
 * NOTE: Data it points to MUST be null-terminated if present.
 *
 * Distinguishes three states: a string, an empty string, and no string at all
 * (default-constructed / nullptr). Intended as a return type for accessors
 * where a missing value must be distinguishable from an empty one, e.g.
 * XML::Node::attribute().
 *
 * The pointed-to string is owned by the caller's source (typically interned
 * storage) and must outlive this object.
 */
class NullableString {
public:
    NullableString() noexcept = default;
    NullableString(std::nullptr_t) noexcept {}
    NullableString(const char* const data) noexcept
        : _data(data) {}
    NullableString(const Inkscape::Util::const_char_ptr& ptr) noexcept
        : _data(ptr.data()) {}

    /** True if a string is present (possibly empty). */
    bool has_value() const noexcept { return _data != nullptr; }
    explicit operator bool() const noexcept { return has_value(); }

    /** True if the string is absent (== !has_value()). */
    bool missing() const noexcept { return _data == nullptr; }

    /** True if a string is present and non-empty. */
    bool has_content() const noexcept { return _data != nullptr && _data[0] != '\0'; }

    /** The raw pointer; nullptr if absent. Use c_str() if null is not acceptable. */
    const char* data() const noexcept { return _data; }

    /** The string, or "" if absent. Always NUL-terminated. */
    const char* c_str() const noexcept { return _data ? _data : ""; }

    /** The string, or @a fallback if absent. */
    const char* value_or(const char* fallback) const noexcept {
        return _data ? _data : fallback;
    }

    /** The string as a string_view; empty view if absent. */
    std::string_view view() const noexcept {
        return _data ? std::string_view(_data) : std::string_view();
    }

    /** Owning copy; empty string if absent. */
    std::string str() const { return c_str(); }

    // The implicit const char*/nullptr_t constructor makes all mixed
    // comparisons (vs string literals, const char*, nullptr) resolve here.
    // An absent string orders before any present string.
    friend bool operator == (const NullableString& a, const NullableString& b) noexcept {
        if (a._data == nullptr || b._data == nullptr) {
            return a._data == b._data;
        }
        return std::strcmp(a._data, b._data) == 0;
    }
    friend std::strong_ordering
    operator <=> (const NullableString& a, const NullableString& b) noexcept {
        if (a._data == nullptr || b._data == nullptr) {
            return a._data == nullptr ? (b._data == nullptr ? std::strong_ordering::equal
                                                            : std::strong_ordering::less)
                                      : std::strong_ordering::greater;
        }
        return std::strcmp(a._data, b._data) <=> 0;
    }

    // Explicit heterogeneous overloads; each covers both operand orders
    // through rewritten candidates (a == b also serves b == a, likewise <=>).
    friend bool operator == (const NullableString& a, const char* b) noexcept {
        return a == NullableString(b);
    }
    friend std::strong_ordering
    operator <=> (const NullableString& a, const char* b) noexcept {
        return a <=> NullableString(b);
    }
    friend bool operator == (const NullableString& a, std::nullptr_t) noexcept {
        return a._data == nullptr;
    }
    friend std::strong_ordering
    operator <=> (const NullableString& a, std::nullptr_t) noexcept {
        return a <=> NullableString(nullptr);
    }

    // vs string_view/std::string: an absent string is never equal,
    // even to an empty view.
    friend bool operator == (const NullableString& a, std::string_view b) noexcept {
        return a._data != nullptr && a.view() == b;
    }
    friend std::strong_ordering
    operator <=> (const NullableString& a, std::string_view b) noexcept {
        if (a._data == nullptr) {
            return std::strong_ordering::less;
        }
        return a.view() <=> b;
    }
    friend bool operator == (const NullableString& a, const std::string& b) noexcept {
        return a == std::string_view(b);
    }
    friend std::strong_ordering
    operator <=> (const NullableString& a, const std::string& b) noexcept {
        return a <=> std::string_view(b);
    }

    // vs Glib::ustring: ustring::c_str() is always NUL-terminated,
    // so this delegates to the const char* semantics.
    friend bool operator == (const NullableString& a, const Glib::ustring& b) noexcept {
        return a == b.c_str();
    }
    friend std::strong_ordering
    operator <=> (const NullableString& a, const Glib::ustring& b) noexcept {
        return a <=> b.c_str();
    }

private:
    const char* _data = nullptr;
};

} // namespace Linea::Util

namespace Inkscape::Util {

inline const_char_ptr::const_char_ptr(const Linea::Util::NullableString& str) noexcept
    : const_char_ptr(str.data()) {}

} // namespace Inkscape::Util

#endif // SEEN_LINEA_UTIL_NULLABLE_STRING_H
