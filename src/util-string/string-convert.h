// SPDX-License-Identifier: GPL-2.0-or-later
//
// String conversion routines

#ifndef INKSCAPE_UTIL_STRING_STRING_CONVERT_H
#define INKSCAPE_UTIL_STRING_STRING_CONVERT_H

#include <cstdint>
#include <string>

namespace Inkscape {

// Convert UTF8-encoded string to wide-character string
std::wstring utf8_to_wstring(const std::string& str);

// Convert null-terminated wide string to UTF8-encoded string
std::string wstring_to_utf8(const wchar_t* wstr);

// Convert single Unicode character into UTF8-encoded string
std::string unicode_char_to_utf8(uint32_t unicode);

} // namespace Inkscape

#endif // INKSCAPE_UTIL_STRING_STRING_CONVERT_H
