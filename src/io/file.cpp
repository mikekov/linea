// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * File operations (independent of GUI)
 *
 * Copyright (C) 2018, 2019 Tavmjong Bah
 *
 * The contents of this file may be used under the GNU General Public License Version 2 or later.
 *
 */

#include "io/file.h"

#include <iostream>
#include <memory>
#include <giomm/file.h>
#include <glibmm/fileutils.h>
#include <glibmm/miscutils.h>
#include <unistd.h>

#include "document-undo.h"
#include "document.h"
#include "extension/db.h"
#include "extension/extension.h"
#include "extension/input.h"
#include "extension/output.h"
#include "extension/system.h" // Extension::open()
#include "object/sp-root.h"
#include "xml/repr.h"

/**
 * Create a blank document, remove any template data.
 * Input: Empty string or template file name.
 */
std::unique_ptr<SPDocument> ink_file_new(const std::string& Template) {
    auto doc = SPDocument::createNewDoc(Template.empty() ? nullptr : Template.c_str(), true);

    if (!doc) {
        std::cerr << "ink_file_new: Did not create new document!" << std::endl;
        return nullptr;
    }

    // Remove all the template info from xml tree
    Inkscape::XML::Node* myRoot = doc->getReprRoot();
    for (const auto name : {"inkscape:templateinfo", "inkscape:_templateinfo"}) // backwards-compatibility
    {
        if (auto node = std::unique_ptr<Inkscape::XML::Node>{sp_repr_lookup_name(myRoot, name)}) {
            Inkscape::DocumentUndo::ScopedInsensitive no_undo(doc.get());
            sp_repr_unparent(node.get());
        }
    }

    return doc;
}

/**
 * Open a document from memory.
 */
std::unique_ptr<SPDocument> ink_file_open(std::span<const char> buffer) {
    auto doc = SPDocument::createNewDocFromMem(buffer);

    if (!doc) {
        std::cerr << "ink_file_open: cannot open file in memory (pipe?)" << std::endl;
        return nullptr;
    }
    return doc;
}

/**
 * Open a document.
 */
std::pair<std::unique_ptr<SPDocument>, Linea::IO::FileError> ink_file_open(const Glib::RefPtr<Gio::File>& file) {
    std::unique_ptr<SPDocument> doc;
    std::string path = file->get_path();

    // TODO: It's useless to catch these exceptions here (and below) unless we do something with them.
    //       If we can't properly handle them (e.g. by showing a user-visible message) don't catch them!
    try {
        doc = Inkscape::Extension::open(nullptr, path.c_str());
    } catch (const Inkscape::Extension::Input::no_extension_found&) {
        return {nullptr, Linea::IO::FileError(Linea::IO::OpenFailure::ExtensionNotFound)};
    } catch (const Inkscape::Extension::Input::open_failed&) {
        return {nullptr, Linea::IO::FileError(Linea::IO::OpenFailure::OpenError)};
    } catch (const Inkscape::Extension::Input::open_cancelled&) {
        return {nullptr, Linea::IO::FileError(Linea::IO::OpenFailure::Cancelled)};
    }

    // Try to open explicitly as SVG.
    // TODO: Why is this necessary? Shouldn't this be handled by the first call already?
    if (!doc) {
        try {
            doc = Inkscape::Extension::open(Inkscape::Extension::db.get(SP_MODULE_KEY_INPUT_SVG), path.c_str());
        } catch (const Inkscape::Extension::Input::no_extension_found&) {
            return {nullptr, Linea::IO::FileError(Linea::IO::OpenFailure::ExtensionNotFound)};
        } catch (const Inkscape::Extension::Input::open_failed&) {
            return {nullptr, Linea::IO::FileError(Linea::IO::OpenFailure::OpenError)};
        } catch (const Inkscape::Extension::Input::open_cancelled&) {
            return {nullptr, Linea::IO::FileError(Linea::IO::OpenFailure::Cancelled)};
        }
    }

    if (!doc) {
        std::cerr << "ink_file_open: '" << path << "' cannot be opened!" << std::endl;
        return {nullptr, Linea::IO::FileError(Linea::IO::OpenFailure::OpenError)};
    }

    return {std::move(doc), Linea::IO::FileError()};
}

namespace Inkscape::IO {

/**
 * Create a temporary filename, which is closed and deleted when deconstructed.
 */
TempFilename::TempFilename(const std::string& pattern) {
    try {
        _tempfd = Glib::file_open_tmp(_filename, pattern.c_str());
    } catch (...) {
        /// \todo Popup dialog here
    }
}

TempFilename::~TempFilename() {
    close(_tempfd);
    unlink(_filename.c_str());
}

/**
 * Takes an absolute file path and returns a second file at the same
 * directory location, if and only if the filename exists and is a file.
 *
 * Returns the empty string if the new file is not found.
 */
std::string find_original_file(const std::string& filepath, const std::string& name) {
    auto path = Glib::path_get_dirname(filepath);
    auto filename = Glib::build_filename(path, name);
    if (Glib::file_test(filename, Glib::FileTest::IS_REGULAR)) {
        return filename;
    }
    return "";
}

} // namespace Inkscape::IO
