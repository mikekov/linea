// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Gio::Actions tied to the application and independent of GUI.
 *
 * Copyright (C) 2018 Tavmjong Bah
 * Copyright (C) 2026 Linea authors
 *
 * The contents of this file may be used under the GNU General Public License Version 2 or later.
 *
 */

#include "actions-base.h"

#include <QCoreApplication>
#include <glibmm/i18n.h>

#include "actions-helper.h"
#include "actions/action-registry.h"
#include "document.h"              // SPDocument
#include "inkscape-version-info.h" // Inkscape version
#include "io/resource.h"
#include "linea-application.h"
#include "object/sp-root.h" // query_all()
#include "page-manager.h"
#include "path-prefix.h" // Extension directory
#include "preferences.h"
#include "selection.h" // Selection
#include "util-string/ustring-format.h"

void print_linea_version() {
    show_output(Inkscape::inkscape_version(), false);
}

#if 0

void active_window_start() {
    active_window_start_helper();
}

void active_window_end() {
    active_window_end_helper();
}

void save_preferences() {
    Inkscape::Preferences::get()->save();
}

void print_debug_info() {
    show_output(Inkscape::debug_info(), false);
}

void print_system_data_directory() {
    show_output(Glib::build_filename(get_inkscape_datadir(), "inkscape"), false);
}

void print_user_data_directory() {
    show_output(Inkscape::IO::Resource::profile_path(), false);
}

// Helper function for query_x(), query_y(), query_width(), and query_height().
void query_dimension(InkscapeApplication* app, bool extent, const Geom::Dim2 axis) {
    SPDocument* document = nullptr;
    Inkscape::Selection* selection = nullptr;
    if (!get_document_and_selection(app, &document, &selection)) {
        return;
    }

    if (selection->isEmpty()) {
        selection->add(document->getRoot());
    }

    bool first = true;
    auto items = selection->items();
    Glib::ustring out = "";
    for (auto item : items) {
        if (!first) {
            out += ",";
        }
        first = false;
        Geom::OptRect area = item->documentVisualBounds();
        if (area) {
            if (extent) {
                out += Inkscape::ustring::format_classic(area->dimensions()[axis]);
            } else {
                out += Inkscape::ustring::format_classic(area->min()[axis]);
            }
        } else {
            out += "0";
        }
    }
    show_output(out, false);
}

void query_x(InkscapeApplication* app) {
    query_dimension(app, false, Geom::X);
}

void query_y(InkscapeApplication* app) {
    query_dimension(app, false, Geom::Y);
}

void query_width(InkscapeApplication* app) {
    query_dimension(app, true, Geom::X);
}

void query_height(InkscapeApplication* app) {
    query_dimension(app, true, Geom::Y);
}

// Helper for query_all()
void query_all_recurse(SPObject* o) {
    auto item = cast<SPItem>(o);
    if (item && item->getId()) {
        Geom::OptRect area = item->documentVisualBounds();
        Glib::ustring out = "";
        if (area) {
            // clang-format off
            out += Glib::ustring(item->getId()) + ",";
            out += Inkscape::ustring::format_classic(area->min()[Geom::X]) + ",";
            out += Inkscape::ustring::format_classic(area->min()[Geom::Y]) + ",";
            out += Inkscape::ustring::format_classic(area->dimensions()[Geom::X]) + ",";
            out += Inkscape::ustring::format_classic(area->dimensions()[Geom::Y]);
            // clang-format on
        }
        show_output(out, false);
        for (auto& child : o->children) {
            query_all_recurse(&child);
        }
    }
}

void query_all(InkscapeApplication* app) {
    SPDocument* doc = app->get_active_document();
    if (!doc) {
        show_output("query_all: no document!");
        return;
    }

    SPObject* o = doc->getRoot();
    if (o) {
        query_all_recurse(o);
    }
}

void query_pages(InkscapeApplication* app) {
    if (SPDocument* doc = app->get_active_document()) {
        auto& pm = doc->getPageManager();
        show_output(Inkscape::ustring::format_classic(pm.getPageCount()));
        return;
    }
    show_output("query-pages: no document!");
}

void pdf_page(int page) {
    INKSCAPE.set_pages(std::to_string(page));
}

void convert_dpi_method(Glib::ustring method) {
    if (method == "none") {
        sp_file_convert_dpi_method_commandline = FILE_DPI_UNCHANGED;
    } else if (method == "scale-viewbox") {
        sp_file_convert_dpi_method_commandline = FILE_DPI_VIEWBOX_SCALED;
    } else if (method == "scale-document") {
        sp_file_convert_dpi_method_commandline = FILE_DPI_DOCUMENT_SCALED;
    } else {
        show_output("dpi_convert_method: invalid option");
    }
}

void no_convert_baseline() {
    sp_no_convert_text_baseline_spacing = true;
}

void active_document_file_name(InkscapeApplication* app) {
    if (SPDocument* doc = app->get_active_document()) {
        show_output(doc->getDocumentFilename());
    } else {
        show_output("active_document_file_name: no document!");
    }
}

const Glib::ustring SECTION_BASE = NC_("Action Section", "Base");
const Glib::ustring SECTION_IMPORT = NC_("Action Section", "Import");
const Glib::ustring SECTION_QUERY = NC_("Action Section", "Query");

std::vector<std::vector<Glib::ustring>> raw_data_base = {
    // clang-format off
    {"app.inkscape-version",      N_("Inkscape Version"),           SECTION_BASE,    N_("Print Inkscape version and exit")                   },
    {"app.active-document-file-name", N_("Active Document File Name"), SECTION_BASE, N_("Print active document file name")                   },
    {"app.active-window-start",   N_("Active Window: Start Call"),  SECTION_BASE,    N_("Start execution in active window")                  },
    {"app.active-window-end",     N_("Active Window: End Call"),    SECTION_BASE,    N_("End execution in active window")                    },
    {"app.save-preferences",      N_("Save Preferences"),           SECTION_BASE,    N_("Make sure the preferences are saved")               },
    {"app.debug-info",            N_("Debug Info"),                 SECTION_BASE,    N_("Print debugging information and exit")              },
    {"app.system-data-directory", N_("System Directory"),           SECTION_BASE,    N_("Print system data directory and exit")              },
    {"app.user-data-directory",   N_("User Directory"),             SECTION_BASE,    N_("Print user data directory and exit")                },
    {"app.action-list",           N_("List Actions"),               SECTION_BASE,    N_("Print a list of actions and exit")                  },
    {"app.list-input-types",      N_("List Input File Extensions"), SECTION_BASE,    N_("Print a list of input file extensions and exit")    },
    {"app.quit",                  N_("Quit"),                       SECTION_BASE,    N_("Quit Inkscape, check for data loss")                },
    {"app.quit-immediate",        N_("Quit Immediately"),           SECTION_BASE,    N_("Immediately quit Inkscape, no check for data loss") },

    {"app.open-page",             N_("Import Page Number"),            SECTION_IMPORT, N_("Select PDF page number to import")                   },
    {"app.convert-dpi-method",    N_("Import DPI Method"),             SECTION_IMPORT, N_("Set DPI conversion method for legacy Inkscape files")},
    {"app.no-convert-baseline",   N_("No Import Baseline Conversion"), SECTION_IMPORT, N_("Do not convert text baselines in legacy Inkscape files") },

    {"app.query-x",               N_("Query X"),                    SECTION_QUERY,   N_("Query 'x' value(s) of selected objects")            },
    {"app.query-y",               N_("Query Y"),                    SECTION_QUERY,   N_("Query 'y' value(s) of selected objects")            },
    {"app.query-width",           N_("Query Width"),                SECTION_QUERY,   N_("Query 'width' value(s) of object(s)")               },
    {"app.query-height",          N_("Query Height"),               SECTION_QUERY,   N_("Query 'height' value(s) of object(s)")              },
    {"app.query-all",             N_("Query All"),                  SECTION_QUERY,   N_("Query 'x', 'y', 'width', and 'height'")             },
    {"app.query-pages",           N_("Query Pages"),                SECTION_QUERY,   N_("Query number of pages in the document")             }
    // clang-format on
};

void add_actions_base(InkscapeApplication* app) {
    auto* gapp = app->gio_app();
    // Note: "radio" actions are just an easy way to set type without using templating.
    // clang-format off
    gapp->add_action(               "inkscape-version",                                    sigc::ptr_fun(&print_inkscape_version)                 );
    gapp->add_action(               "active-document-file-name",                           sigc::bind(sigc::ptr_fun(&active_document_file_name), app) );
    gapp->add_action(               "active-window-start",                                 sigc::ptr_fun(&active_window_start)                    );
    gapp->add_action(               "active-window-end",                                   sigc::ptr_fun(&active_window_end)                      );
    gapp->add_action(               "save-preferences",                                    sigc::ptr_fun(&save_preferences)                       );
    gapp->add_action(               "debug-info",                                          sigc::ptr_fun(&print_debug_info)                       );
    gapp->add_action(               "system-data-directory",                               sigc::ptr_fun(&print_system_data_directory)            );
    gapp->add_action(               "user-data-directory",                                 sigc::ptr_fun(&print_user_data_directory)              );
    gapp->add_action(               "action-list",        sigc::mem_fun(*app, &InkscapeApplication::print_action_list)                            );
    gapp->add_action(               "list-input-types",   sigc::mem_fun(*app, &InkscapeApplication::print_input_type_list)                        );
    gapp->add_action(               "quit",               sigc::mem_fun(*app, &InkscapeApplication::on_quit)                                      );
    gapp->add_action(               "quit-immediate",     sigc::mem_fun(*app, &InkscapeApplication::on_quit_immediate)                            );

    gapp->add_action_radio_integer( "open-page",                                           sigc::ptr_fun(&pdf_page),                             0);
    gapp->add_action_radio_string(  "convert-dpi-method",                                  sigc::ptr_fun(&convert_dpi_method),              "none");
    gapp->add_action(               "no-convert-baseline",                                 sigc::ptr_fun(&no_convert_baseline)                    );


    gapp->add_action(               "query-x",            sigc::bind(sigc::ptr_fun(&query_x),                   app)        );
    gapp->add_action(               "query-y",            sigc::bind(sigc::ptr_fun(&query_y),                   app)        );
    gapp->add_action(               "query-width",        sigc::bind(sigc::ptr_fun(&query_width),               app)        );
    gapp->add_action(               "query-height",       sigc::bind(sigc::ptr_fun(&query_height),              app)        );
    gapp->add_action(               "query-all",          sigc::bind(sigc::ptr_fun(&query_all),                 app)        );
    gapp->add_action(               "query-pages",        sigc::bind(sigc::ptr_fun(&query_pages),               app)        );
    // clang-format on

    // Revision string is going to be added to the actions interface so it can be queried for existance by GApplication
    gapp->add_action(Inkscape::inkscape_revision(), [=]() { g_warning("Don't call this action"); });

    app->get_action_extra_data().add_data(raw_data_base);
}

#endif

namespace {

void app_quit(LineaApplication* app) {
    // destroy_all() runs the unsaved-changes checks; a false return means
    // the user cancelled a save dialog, so don't quit in that case
    if (app->destroy_all()) {
        QCoreApplication::quit();
    }
}

void app_quit_immediate(LineaApplication* /*app*/) {
    QCoreApplication::quit();
}

void app_linea_version(LineaApplication* /*app*/) {
    print_linea_version();
}

void app_action_list(LineaApplication* /*app*/) {
    for (const auto& id : ActionRegistry::get().actionIds()) {
        show_output(Glib::ustring(id), false);
    }
}

void app_save_preferences(LineaApplication* /*app*/) {
    Inkscape::Preferences::get()->save();
}

void print_debug_info(LineaApplication* /*app*/) {
    show_output(Inkscape::debug_info(), false);
}

void print_system_data_directory(LineaApplication* /*app*/) {
    show_output(Glib::build_filename(get_inkscape_datadir(), "inkscape"), false);
}

void print_user_data_directory(LineaApplication* /*app*/) {
    show_output(Inkscape::IO::Resource::profile_path(), false);
}

void active_document_file_name(LineaApplication* app) {
    if (SPDocument* doc = app->get_active_document()) {
        show_output(doc->getDocumentFilename());
    } else {
        show_output("active_document_file_name: no document!");
    }
}

// Helper for query_x/query_y (extent=false) and query_width/query_height
// (extent=true): comma-separated positions or extents along `axis` for each
// selected item, or the whole document when nothing is selected.
void query_dimension(LineaApplication* app, bool extent, const Geom::Dim2 axis) {
    SPDocument* document = nullptr;
    Inkscape::Selection* selection = nullptr;
    if (!get_document_and_selection(app, &document, &selection)) {
        return;
    }

    if (selection->isEmpty()) {
        selection->add(document->getRoot());
    }

    bool first = true;
    Glib::ustring out = "";
    for (auto item : selection->items()) {
        if (!first) {
            out += ",";
        }
        first = false;
        Geom::OptRect area = item->documentVisualBounds();
        if (area) {
            out += Inkscape::ustring::format_classic(extent ? area->dimensions()[axis] : area->min()[axis]);
        } else {
            out += "0";
        }
    }
    show_output(out, false);
}

void query_x(LineaApplication* app) {
    query_dimension(app, false, Geom::X);
}

void query_y(LineaApplication* app) {
    query_dimension(app, false, Geom::Y);
}

void query_width(LineaApplication* app) {
    query_dimension(app, true, Geom::X);
}

void query_height(LineaApplication* app) {
    query_dimension(app, true, Geom::Y);
}

// Helper for query_all()
void query_all_recurse(SPObject* o) {
    auto item = cast<SPItem>(o);
    if (item && item->getId()) {
        Geom::OptRect area = item->documentVisualBounds();
        Glib::ustring out = "";
        if (area) {
            // clang-format off
            out += Glib::ustring(item->getId()) + ",";
            out += Inkscape::ustring::format_classic(area->min()[Geom::X]) + ",";
            out += Inkscape::ustring::format_classic(area->min()[Geom::Y]) + ",";
            out += Inkscape::ustring::format_classic(area->dimensions()[Geom::X]) + ",";
            out += Inkscape::ustring::format_classic(area->dimensions()[Geom::Y]);
            // clang-format on
        }
        show_output(out, false);
        for (auto& child : o->children) {
            query_all_recurse(&child);
        }
    }
}

void query_all(LineaApplication* app) {
    SPDocument* doc = app->get_active_document();
    if (!doc) {
        show_output("query_all: no document!");
        return;
    }

    if (SPObject* o = doc->getRoot()) {
        query_all_recurse(o);
    }
}

void query_pages(LineaApplication* app) {
    if (SPDocument* doc = app->get_active_document()) {
        show_output(Inkscape::ustring::format_classic(doc->getPageManager().getPageCount()));
        return;
    }
    show_output("query-pages: no document!");
}

static auto app_action_defs = std::to_array<ActionSpec<LineaApplication*>>({
    {"quit", N_("Quit"), NC_("Action Section", "Application"), N_("Quit Linea, checking for data loss"), nullptr,
     app_quit},
    {"quit-immediate", N_("Quit Immediately"), NC_("Action Section", "Application"),
     N_("Immediately quit Linea, no check for data loss"), nullptr, app_quit_immediate},
    {"inkscape-version", N_("Inkscape Version"), NC_("Action Section", "Application"), N_("Print Linea version"),
     nullptr, app_linea_version},
    {"action-list", N_("List Actions"), NC_("Action Section", "Application"), N_("Print a list of actions"), nullptr,
     app_action_list},
    {"save-preferences", N_("Save Preferences"), NC_("Action Section", "Application"),
     N_("Make sure the preferences are saved"), nullptr, app_save_preferences},
    {"debug-info", N_("Debug Info"), NC_("Action Section", "Application"), N_("Print debugging information"), nullptr,
     print_debug_info},
    {"system-data-directory", N_("System Directory"), NC_("Action Section", "Application"),
     N_("Print system data directory"), nullptr, print_system_data_directory},
    {"user-data-directory", N_("User Directory"), NC_("Action Section", "Application"), N_("Print user data directory"),
     nullptr, print_user_data_directory},
    {"active-document-file-name", N_("Active Document File Name"), NC_("Action Section", "Application"),
     N_("Print active document file name"), nullptr, active_document_file_name},

    {"query-x", N_("Query X"), NC_("Action Section", "Query"), N_("Query 'x' value(s) of selected objects"), nullptr,
     query_x},
    {"query-y", N_("Query Y"), NC_("Action Section", "Query"), N_("Query 'y' value(s) of selected objects"), nullptr,
     query_y},
    {"query-width", N_("Query Width"), NC_("Action Section", "Query"), N_("Query 'width' value(s) of object(s)"),
     nullptr, query_width},
    {"query-height", N_("Query Height"), NC_("Action Section", "Query"), N_("Query 'height' value(s) of object(s)"),
     nullptr, query_height},
    {"query-all", N_("Query All"), NC_("Action Section", "Query"), N_("Query 'x', 'y', 'width', and 'height'"), nullptr,
     query_all},
    {"query-pages", N_("Query Pages"), NC_("Action Section", "Query"), N_("Query number of pages in the document"),
     nullptr, query_pages},
});

} // namespace

void add_actions_base(LineaApplication* app) {
    ActionRegistry::get().registerActions(app, app_action_defs);
}
