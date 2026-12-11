// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef SEEN_SYS_H
#define SEEN_SYS_H

/*
 * System abstraction utility routines
 *
 * WARNING:
 *   Most of these routines should not be used. Filenames should always
 *   be std::string, not utf8 encoded. Filenames should be converted
 *   to/from Glib::ustring when used in the GUI.
 *
 * Authors:
 *   Jon A. Cruz <jon@joncruz.org>
 *
 * Copyright (C) 2004-2005 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include <cstdio>
#include <string>
#include <glib.h>
#include <glibmm/ustring.h>

/*#####################
## U T I L I T Y
#####################*/

namespace Inkscape::IO {

void dump_fopen_call(const char* utf8name, const char* id);

FILE* fopen_utf8name(const char* utf8name, const char* mode);

bool file_test(const char* utf8name, GFileTest test);

bool file_is_writable(const char* utf8name);

Glib::ustring sanitizeString(const char* str);

Glib::ustring get_file_extension(const Glib::ustring& path);

std::string get_file_extension(const std::string& path);
void remove_file_extension(std::string& path);

/**
 * Changes the extension of a filename.
 *
 * If the original filename already has this extension, it will not be changed.
 * If the original filename does not have any extension, the new extension will be appended.
 *
 * Examples when trying to swap in ".svg":
 *   "hello.txt" -> "hello.svg"
 *   "hello.svg" -> "hello.svg"
 *   "hello" -> "hello.svg"
 *
 * @param path original filename or path, to be modified in-place
 * @param new_ext the new filename extension suffix (like ".svg")
 */
void swap_file_extension(std::string& path, const std::string& new_ext);

} // namespace Inkscape::IO

#endif // SEEN_SYS_H
