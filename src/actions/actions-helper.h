// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Gio::Actions for selection tied to the application and without GUI.
 *
 * Copyright (C) 2018 Tavmjong Bah
 *
 * The contents of this file may be used under the GNU General Public License Version 2 or later.
 *
 */

#ifndef INK_ACTIONS_HELPER_H
#define INK_ACTIONS_HELPER_H

#include <string>
#include <vector>
#include <giomm.h>

namespace Glib {
class ustring;
} // namespace Glib

class InkscapeApplication;
class LineaApplication;
class LineaWindow;
class SPDocument;

namespace Linea {
class Selection;
} // namespace Linea

using action_vector_t = std::vector<std::pair<std::string, Glib::VariantBase>>;

void active_window_start_helper();
void active_window_end_helper();
// Enabled-state predicate for window-scoped actions that need a live document.
bool has_document(LineaWindow* win);
std::string get_active_desktop_commands_location();
void show_output(const Glib::ustring& data, bool is_cerr = true);
bool get_document_and_selection(LineaApplication* app, SPDocument** document, Linea::Selection** selection);
// bool get_document_and_selection(LineaApplication* app, SPDocument** document, Linea::Selection** selection);
std::string to_string_for_actions(double x);

#endif // INK_ACTIONS_HELPER_H
