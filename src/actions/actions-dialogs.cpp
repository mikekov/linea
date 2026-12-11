// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Actions for opening dialogs.
 *
 * Copyright (C) 2020 Tavmjong Bah
 *
 * The contents of this file may be used under the GNU General Public License Version 2 or later.
 *
 */

#include "actions-dialogs.h"

#include <QDialog>
#include <QPoint>
#include <QPointer>
#include <QVBoxLayout>
#include <array>
#include <glibmm/i18n.h>

#include "action-meta.h"
#include "action-registry.h"
#include "dialog/settings-dialog.h"
#include "filter-gallery.h"
#include "linea-application.h"
#include "linea-window.h"
#include "qt/ui/about-widget.h"
#include "qt/ui/dialog-utils.h"
#include "qt/ui/dialog/scripting-dialog.h"
#include "qt/ui/filter/filter-editor.h"
#include "qt/ui/stock-symbol-source.h"
#include "qt/ui/symbols-widget.h"
#include "ui/desktop/desktop-widget.h"
#include "util/filter-utils.h"

#if 0              // GTK action definitions — kept for reference, replaced by Qt table below
#include <giomm.h> // Not <gtkmm.h>! To eventually allow a headless version!

#include "actions-helper.h"
#include "inkscape-application.h"
#include "ui/dialog/dialog-container.h"
#include "ui/dialog/dialog-data.h"

// Note the "AttrDialog" is now part of the "XMLDialog" and the "Style" dialog is part of the "Selectors" dialog.
// Also note that the "AttrDialog" does not correspond to SP_VERB_DIALOG_ATTR!!!!! (That would be the "ObjectAttributes" dialog.)

const Glib::ustring SECTION = NC_("Action Section", "Dialog");

static const std::vector<std::vector<Glib::ustring>> raw_data_dialogs = {
    // clang-format off
    {"win.dialog-open('AlignDistribute')",    N_("Open Align and Distribute"), SECTION,  N_("Align and distribute objects")                                                           },
    {"win.dialog-open('CloneTiler')",         N_("Open Clone Tiler"),          SECTION,  N_("Create multiple clones of selected object, arranging them into a pattern or scattering") },
    {"win.dialog-open('DebugWindow')",        N_("Open Debugger"),             SECTION,  N_("Open debugger")                                                                      },
    {"win.dialog-open('DocumentProperties')", N_("Open Document Properties"),  SECTION,  N_("Edit properties of this document (to be saved with the document)")                       },
    {"win.dialog-open('DocumentResources')",  N_("Open Document Resources"),   SECTION,  N_("Show document overview and resources") },
    {"win.dialog-open('ExtensionsGallery')",  N_("Open Extension Gallery"),    SECTION,  N_("Show and run available extensions") },
    {"win.dialog-open('Export')",             N_("Open Export"),               SECTION,  N_("Export this document or a selection as a PNG image")                                     },
    {"win.dialog-open('FillStroke')",         N_("Open Fill and Stroke"),      SECTION,  N_("Edit objects' colors, gradients, arrowheads, and other fill and stroke properties...")   },
    {"win.dialog-open('FilterEffects')",      N_("Open Filter Effects"),       SECTION,  N_("Manage, edit, and apply SVG filters")                                                    },
    {"win.dialog-open('FilterGallery')",      N_("Open Filter Gallery"),       SECTION,  N_("Show and apply available filters") },
    {"win.dialog-open('Find')",               N_("Open Find"),                 SECTION,  N_("Find objects in document")                                                               },
    {"win.dialog-open('FontCollections')",    N_("Open Font Collections"),     SECTION,  N_("Manage Font Collections")                                                                },
    {"win.dialog-open('IconPreview')",        N_("Open Icon Preview"),         SECTION,  N_("Preview Icon")                                                                           },
    {"win.dialog-open('Input')",              N_("Open Input"),                SECTION,  N_("Configure extended input devices, such as a graphics tablet")                            },
    {"win.dialog-open('LivePathEffect')",     N_("Open Live Path Effect"),     SECTION,  N_("Manage, edit, and apply path effects")                                                   },
    {"win.dialog-open('ObjectProperties')",   N_("Open Object Properties"),    SECTION,  N_("Edit the object attributes (context dependent)...")                                      },
    {"win.dialog-open('Objects')",            N_("Open Objects"),              SECTION,  N_("View Objects")                                                                           },
    {"win.dialog-open('Preferences')",        N_("Open Preferences"),          SECTION,  N_("Edit global Inkscape preferences")                                                       },
    {"win.dialog-open('Selectors')",          N_("Open Selectors"),            SECTION,  N_("View and edit CSS selectors and styles")                                                 },
    {"win.dialog-open('SVGFonts')",           N_("Open SVG Fonts"),            SECTION,  N_("Edit SVG fonts")                                                                         },
    // TRANSLATORS: "Swatches" -> color samples
    {"win.dialog-open('Swatches')",           N_("Open Swatches"),             SECTION,  N_("Select colors from a swatches palette")                                                  },
    {"win.dialog-open('Symbols')",            N_("Open Symbols"),              SECTION,  N_("Select symbol from a symbols palette")                                                   },
    {"win.dialog-open('Text')",               N_("Open Text"),                 SECTION,  N_("View and select font family, font size and other text properties")                       },
    {"win.dialog-open('Trace')",              N_("Open Trace"),                SECTION,  N_("Create one or more paths from a bitmap by tracing it")                                   },
    {"win.dialog-open('Transform')",          N_("Open Transform"),            SECTION,  N_("Precisely control objects' transformations")                                             },
    {"win.dialog-open('UndoHistory')",        N_("Open Undo History"),         SECTION,  N_("Undo History")                                                                           },
    {"win.dialog-open('XMLEditor')",          N_("Open XML Editor"),           SECTION,  N_("View and edit the XML tree of the document")                                             },
    {"app.preferences",                       N_("Open Preferences"),          SECTION,  N_("Edit global Inkscape preferences")                                                       },
#if WITH_LIBSPELLING
    {"win.dialog-open('Spellcheck')",         N_("Open Spellcheck"),           SECTION,  N_("Check spelling of text in document")                                                     },
#endif
#if DEBUG
    {"win.dialog-open('Prototype')",          N_("Open Prototype"),            SECTION,  N_("Prototype Dialog")                                                                       },
#endif

    {"win.dialog-toggle",                     N_("Toggle all dialogs"),        SECTION,  N_("Show or hide all dialogs")                                                               },
    // clang-format on
};

/**
 * Open dialog.
 */
void
dialog_open(const Glib::VariantBase& value, LineaWindow *win)
{
    Glib::Variant<Glib::ustring> s = Glib::VariantBase::cast_dynamic<Glib::Variant<Glib::ustring> >(value);
    auto dialog = s.get();

    if (!win) {
        show_output("dialog_toggle: no inkscape window!");
        return;
    }

    auto const &dialog_data = get_dialog_data();
    auto dialog_it = dialog_data.find(dialog);
    if (dialog_it == dialog_data.end()) {
        show_output(Glib::ustring("dialog_open: invalid dialog name: ") + dialog.raw());
        return;
    }

    SPDesktop* dt = win->get_desktop();
    if (!dt) {
        show_output("dialog_toggle: no desktop!");
        return;
    }

    // Inkscape::UI::Dialog::DialogContainer *container = dt->getContainer();
    // container->new_dialog(dialog);
}

/**
 * Toggle between showing and hiding dialogs.
 */
void
dialog_toggle(LineaWindow *win)
{
    SPDesktop* dt = win->get_desktop();
    if (!dt) {
        show_output("dialog_toggle: no desktop!");
        return;
    }

    // Keep track of state?
    // auto action = win->lookup_action("dialog-toggle");
    // if (!action) {
    //     show_output("dialog_toggle: action 'dialog-toggle' missing!");
    //     return;
    // }

    // auto saction = std::dynamic_pointer_cast<Gio::SimpleAction>(action);
    // if (!saction) {
    //     show_output("dialog_toogle: action 'dialog_switch' not SimpleAction!");
    //     return;
    // }

    // saction->get_state();

    // Inkscape::UI::Dialog::DialogContainer *container = dt->getContainer();
    // container->toggle_dialogs();
}

void add_actions_dialogs(InkscapeApplication *app)
{
    app->get_action_extra_data().add_data(raw_data_dialogs);
}

void add_actions_dialogs(LineaWindow *win)
{
    auto String = Glib::VARIANT_TYPE_STRING;

    // clang-format off
    win->add_action_with_parameter( "dialog-open",  String, sigc::bind(sigc::ptr_fun(&dialog_open),   win));
    win->add_action(                "dialog-toggle",        sigc::bind(sigc::ptr_fun(&dialog_toggle), win));
    // clang-format on

    // macOS automatically uses app.preferences in the application menu
    //QT TODO
    /*
    auto gapp = win->get_application();
    gapp->add_action("preferences", [] { dialog_open(Glib::Variant<Glib::ustring>::create("Preferences"), InkscapeApplication::instance()->get_active_window()); });

    auto app = InkscapeApplication::instance();
    if (!app) {
        show_output("add_actions_dialogs: no app!");
        return;
    }

    app->get_action_extra_data().add_data(raw_data_dialogs);
    */
}
#endif // 0 (GTK action definitions)

// Qt action definitions

namespace {

const Glib::ustring SECTION = NC_("Action Section", "Dialog");

static void open_filter_gallery(LineaWindow* win) {
    Linea::UI::openSharedDialog(
        win, {
                 .prefsPath = "/dialogs/filtergallery",
                 .title = QObject::tr("Filter Gallery"),
                 .defaultSize = {640, 720},
                 .create =
                     [win](QDialog* parent) {
                         auto gallery = new Linea::UI::FilterGallery(parent);
                         auto apply = [window = QPointer<LineaWindow>(win)](const QString& id) {
                             if (window && window->get_desktop()) {
                                 Linea::apply_filter_effect_to_selection(window->get_desktop(),
                                                                         id.toUtf8().constData());
                             }
                         };
                         QObject::connect(gallery, &Linea::UI::FilterGallery::itemActivated, gallery, apply);
                         QObject::connect(gallery, &Linea::UI::FilterGallery::actionRequested, gallery, apply);
                         return gallery;
                     },
             });
}

static void open_filter_editor(LineaWindow* win) {
    Linea::UI::openSharedDialog(
        win, {
                 .prefsPath = "/dialogs/filtereditor",
                 .title = QObject::tr("Filter Editor"),
                 .defaultSize = {640, 720},
                 .create =
                     [win](QDialog* parent) {
                         auto editor = new Linea::UI::FilterEditor(parent);
                         editor->setDesktop(win->get_desktop());
                         return editor;
                     },
                 .setDesktop = [](QWidget* widget,
                                  SPDesktop* dt) { static_cast<Linea::UI::FilterEditor*>(widget)->setDesktop(dt); },
             });
}

static void open_symbols(LineaWindow* win) {
    Linea::UI::openSharedDialog(win, {
                                         .prefsPath = "/dialogs/symbols",
                                         .title = QObject::tr("Symbols"),
                                         .defaultSize = {480, 600},
                                         .create =
                                             [](QDialog* parent) {
                                                 auto widget = new Linea::UI::SymbolsWidget(parent);
                                                 // The source self-loads all stock symbol sets in its constructor;
                                                 // parent it to the widget so it dies with the dialog.
                                                 new Linea::UI::StockSymbolsSource(widget, widget);
                                                 return widget;
                                             },
                                     });
}

static QPointer<Linea::UI::ScriptingDialog> scripting_dialog;

static void open_scripting(LineaWindow* win) {
    if (!win) return;
    if (scripting_dialog) {
        scripting_dialog->show();
        scripting_dialog->raise();
        scripting_dialog->activateWindow();
        return;
    }

    auto dialog = new Linea::UI::ScriptingDialog(LINEA_APP, win);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    scripting_dialog = dialog;
    dialog->show();
}

static void open_extension_gallery(LineaWindow* /*win*/) {}
static void toggle_dialogs(LineaWindow* wnd) {
    wnd->toggleDialogs();
}
static bool dialogs_floating(LineaWindow* wnd) {
    return wnd->dialogsFloating();
}
static void toggle_xml_tree(LineaWindow* wnd) {
    if (auto dtw = wnd ? wnd->getDesktopWidget() : nullptr) dtw->toggleXmlTree();
}
static bool xml_tree_shown(LineaWindow* wnd) {
    auto dtw = wnd ? wnd->getDesktopWidget() : nullptr;
    return dtw && dtw->xmlTreeShown();
}
static void toggle_home_page(LineaWindow* wnd) {
    wnd->toggleHomePage();
}
static bool is_home_page_visible(LineaWindow* wnd) {
    return wnd->isHomePageVisible();
}

const Glib::ustring ABOUT_SECTION = NC_("Action Section", "Help");
QPointer<Linea::UI::AboutWidget> about_widget;

static void show_about(LineaWindow* window) {
    if (!window) return;

    if (!about_widget) {
        about_widget = new Linea::UI::AboutWidget(window);
    }

    about_widget->adjustSize();
    about_widget->show();
    about_widget->raise();
    about_widget->activateWindow();

    auto center = window->mapToGlobal(window->rect().center());
    about_widget->move(center - QPoint(about_widget->width() / 2, about_widget->height() / 2));
}

void open_settings(LineaWindow* wnd) {
    Linea::UI::SettingsDialog dialog(wnd);
    dialog.exec();
}

static auto dialog_entries = std::to_array<ActionSpec<LineaWindow>>({
    // clang-format off
    {"dialog-open-filter-gallery", N_("Open Filter Gallery"), SECTION,
     N_("Show and apply available filters"), "color-filters", open_filter_gallery},
    {"dialog-open-filter-editor", N_("Open Filter Editor"), SECTION,
     N_("Manage, edit, and apply SVG filters"), "dialog-filters", open_filter_editor},
    {"dialog-open-filter-effects", N_("Open Filter Effects"), SECTION,
     N_("Manage, edit, and apply SVG filters"), "dialog-filters", open_filter_editor},
    {"dialog-open-symbols", N_("Open Symbols"), SECTION,
     N_("Select symbol from a symbols palette"), "symbols", open_symbols},
    {"dialog-open-extension-gallery", N_("Open Extension Gallery"), SECTION,
     N_("Show and run available extensions"), "dialog-extensions", open_extension_gallery},
    {"dialog-open-scripting", N_("Open Script Editor"), SECTION,
     N_("Edit and run scripts"), "dialog-scripts", open_scripting},
    {"toggle-panel-docking", N_("Toggle Dialogs"), SECTION,
     N_("Dock or collapse all dialogs"), "panel-left", toggle_dialogs, dialogs_floating, nullptr, nullptr, "panel-left-2" },
    {"dialog-toggle-xml", N_("Toggle XML Tree"), SECTION,
     N_("Switch between object tree and XML tree"), "document-metadata",
     toggle_xml_tree, xml_tree_shown, nullptr, nullptr, "go-back"},
    {"toggle-home-page", N_("Toggle Home Page"), SECTION,
     N_("Toggle the home page with recent files, templates, and crash recovery"), "home", toggle_home_page, is_home_page_visible, nullptr, nullptr, "home-2"},
    {"about-linea", N_("About Linea"), ABOUT_SECTION,
     N_("Show information about Linea"), nullptr, show_about},
    {"dialog-open-settings", N_("Open Settings"), SECTION,
     N_("Open the settings dialog"), "settings", open_settings},
    // clang-format on
});

} // namespace

void add_actions_dialogs(LineaApplication* app) {
    auto& registry = ActionRegistry::get();
    registry.registerActions(app, dialog_entries);
}
