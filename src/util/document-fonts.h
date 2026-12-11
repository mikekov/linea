// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Header file that defines the singleton DocumentFonts class.
 * This is a singleton class.
 *
 * Authors:
 *   Vaibhav Malik <vaibhavmalik2018@gmail.com>
 *
 * The contents of this file may be used under the GNU General Public License Version 2 or later.
 */

#ifndef INKSCAPE_UTIL_DOCUMENT_FONTS_H
#define INKSCAPE_UTIL_DOCUMENT_FONTS_H

#include <map>
#include <set>
#include <vector>
#include <glibmm/ustring.h>
#include <sigc++/connection.h>
#include <sigc++/signal.h>

namespace Inkscape {

class DocumentFonts {
public:
    static DocumentFonts* get();

    void clear();
    // void print_document_fonts();
    void update_document_fonts(const std::map<Glib::ustring, std::set<Glib::ustring>>& font_data);
    const std::set<Glib::ustring>& get_fonts() const;

    // Signals
    sigc::connection connectUpdate(sigc::slot<void()> slot) { return update_signal.connect(slot); }

private:
    DocumentFonts() = default;

    std::set<Glib::ustring> _document_fonts;

    // Signals
    sigc::signal<void()> update_signal;
};

} // namespace Inkscape

#endif // INKSCAPE_UTIL_DOCUMENT_FONTS_H
