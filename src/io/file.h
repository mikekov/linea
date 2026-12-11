// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * File operations (independent of GUI)
 *
 * Copyright (C) 2018 Tavmjong Bah
 * Copyright (C) 2026 Authors
 *
 * The contents of this file may be used under the GNU General Public License Version 2 or later.
 *
 */

#ifndef INK_FILE_IO_H
#define INK_FILE_IO_H

#include <memory>
#include <span>
#include <string>
#include <glibmm/refptr.h>

#include "io/file-error.h"

namespace Gio {
class File;
} // namespace Gio

class SPDocument;

std::unique_ptr<SPDocument> ink_file_new(const std::string& Template = "");
std::unique_ptr<SPDocument> ink_file_open(std::span<const char> buffer);
std::pair<std::unique_ptr<SPDocument>, Linea::IO::FileError> ink_file_open(const Glib::RefPtr<Gio::File>& file);

namespace Inkscape::IO {

class TempFilename {
public:
    TempFilename(const std::string& pattern);
    ~TempFilename();

    const std::string& get_filename() const { return _filename; }

private:
    std::string _filename;
    int _tempfd = 0;
};

std::string find_original_file(const std::string& filepath, const std::string& name);

} // namespace Inkscape::IO

// To do:
// ink_file_save()
// ink_file_export()
// ink_file_import()

#endif // INK_FILE_IO_H
