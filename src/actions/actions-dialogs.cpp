// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Actions for opening dialogs.
 *
 * Copyright (C) 2020 Tavmjong Bah
 *
 * The contents of this file may be used under the GNU General Public License Version 2 or
 * later.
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
#include "actions-helper.h"
#include "desktop.h"
#include "dialog/settings-dialog.h"
#include "extension-gallery.h"
#include "filter-gallery.h"
#include "linea-application.h"
#include "linea-window.h"
#include "preferences.h"
#include "qt/ui/about-widget.h"
#include "qt/ui/dialog-utils.h"
#include "qt/ui/dialog/scripting-dialog.h"
#include "qt/ui/filter/filter-editor.h"
#include "qt/ui/stock-symbol-source.h"
#include "qt/ui/symbols-widget.h"
#include "qt/util/virtual-node-type.h"
#include "ui/desktop/desktop-widget.h"
#include "util/filter-utils.h"

void open_filter_editor(LineaWindow* win, SPFilter* filter) {
    auto dialog = Linea::UI::openSharedDialog(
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
                 .setDesktop =
                     [](QWidget* widget, SPDesktop* dt) {
                         static_cast<Linea::UI::FilterEditor*>(widget)->setDesktop(dt);
                     },
             });
    if (dialog) {
        if (auto editor = dialog->findChild<Linea::UI::FilterEditor*>()) {
            editor->selectFilter(filter);
        }
    }
}

namespace {

const Glib::ustring SECTION = NC_("Action Section", "Dialog");

/// Select a virtual node in the object tree; the tree's selection signal then
/// drives the desktop (clears the object selection, switches tools, and opens
/// the node's properties panel) through the normal tree → panel path.
void select_virtual_node(Linea::UI::SPDesktopWidget* widget, Linea::UI::VirtualNodeType type) {
    if (!widget) return;
    widget->selectVirtualNode(type);
}

[[maybe_unused]] void
select_virtual_node(SPDesktop* desktop, Linea::UI::VirtualNodeType type) {
    select_virtual_node(desktop ? desktop->getDesktopWidget() : nullptr, type);
}

void select_virtual_node(LineaWindow* win, Linea::UI::VirtualNodeType type) {
    select_virtual_node(win ? win->getDesktopWidget() : nullptr, type);
}

void open_document_properties(LineaWindow* win) {
    select_virtual_node(win, Linea::UI::VirtualNodeType::Document);
}

void open_display_properties(LineaWindow* win) {
    select_virtual_node(win, Linea::UI::VirtualNodeType::Display);
}

void open_pages(LineaWindow* win) {
    select_virtual_node(win, Linea::UI::VirtualNodeType::Pages);
}

void open_styles(LineaWindow* win) {
    select_virtual_node(win, Linea::UI::VirtualNodeType::Styles);
}

void open_about(LineaWindow* win) {
    select_virtual_node(win, Linea::UI::VirtualNodeType::About);
}

void open_grids(LineaWindow* win) {
    select_virtual_node(win, Linea::UI::VirtualNodeType::Grids);
}

void open_guides(LineaWindow* win) {
    select_virtual_node(win, Linea::UI::VirtualNodeType::Guides);
}

void open_symbols(LineaWindow* win) {
    select_virtual_node(win, Linea::UI::VirtualNodeType::Symbols);
}

void open_filter_gallery(LineaWindow* win) {
    if (!win) return;

    Linea::UI::openSharedDialog(
        win,
        {
            .prefsPath = "/dialogs/filtergallery",
            .title = QObject::tr("Filter Gallery"),
            .defaultSize = {640, 720},
            .create =
                [win](QDialog* parent) {
                    auto gallery = new Linea::UI::FilterGallery(parent);
                    auto apply = [window = QPointer<LineaWindow>(win)](const QString& id) {
                        if (window && window->get_desktop()) {
                            Linea::apply_filter_effect_to_selection(
                                window->get_desktop(), id.toUtf8().constData());
                        }
                    };
                    QObject::connect(
                        gallery, &Linea::UI::FilterGallery::itemActivated, gallery, apply);
                    QObject::connect(
                        gallery, &Linea::UI::FilterGallery::actionRequested, gallery, apply);
                    return gallery;
                },
        });
}

void open_filter_editor_ex(LineaWindow* win) {
    open_filter_editor(win, nullptr);
}

void open_symbols_dialog(LineaWindow* win) {
    if (!win) return;

    Linea::UI::openSharedDialog(
        win, {
                 .prefsPath = "/dialogs/symbols",
                 .title = QObject::tr("Symbols"),
                 .defaultSize = {480, 600},
                 .margins = {8, 8, 8, 8},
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

void open_scripting(LineaWindow* win) {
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

void open_extension_gallery(LineaWindow* win) {
    if (!win) return;

    Linea::UI::openSharedDialog(
        win,
        {
            .prefsPath = "/dialogs/extension-gallery",
            .title = QObject::tr("Extension Gallery"),
            .defaultSize = {640, 720},
            .margins = {8, 8, 8, 8},
            .create =
                [win](QDialog* parent) {
                    auto gallery = new Linea::UI::ExtensionGallery(parent);
                    auto apply = [window = QPointer<LineaWindow>(win)](const QString& id) {
                        if (window && window->get_desktop()) {
                            Linea::apply_filter_effect_to_selection(
                                window->get_desktop(), id.toUtf8().constData());
                        }
                    };
                    QObject::connect(
                        gallery, &Linea::UI::ExtensionGallery::itemActivated, gallery, apply);
                    QObject::connect(
                        gallery, &Linea::UI::ExtensionGallery::actionRequested, gallery,
                        apply);
                    return gallery;
                },
        });
}

void toggle_dialogs(LineaWindow* wnd) {
    wnd->toggleDialogs();
}
bool dialogs_floating(LineaWindow* wnd) {
    return wnd->dialogsFloating();
}
void toggle_xml_tree(LineaWindow* wnd) {
    if (auto dtw = wnd ? wnd->getDesktopWidget() : nullptr) dtw->toggleXmlTree();
}
void toggle_object_tree_expansion(LineaWindow* wnd) {
    if (auto dtw = wnd ? wnd->getDesktopWidget() : nullptr) dtw->toggleObjectTreeExpansion();
}
bool object_tree_any_expanded(LineaWindow* wnd) {
    auto dtw = wnd ? wnd->getDesktopWidget() : nullptr;
    return dtw && dtw->objectTreeAnyExpanded();
}
void toggle_object_tree_layers_only(LineaWindow* wnd) {
    if (auto dtw = wnd ? wnd->getDesktopWidget() : nullptr) dtw->toggleObjectTreeLayersOnly();
}
bool object_tree_layers_only(LineaWindow* wnd) {
    auto dtw = wnd ? wnd->getDesktopWidget() : nullptr;
    return dtw && dtw->objectTreeLayersOnly();
}
void toggle_object_tree_expand_to_layer(LineaWindow*) {
    auto prefs = Linea::Preferences::get();
    constexpr auto path = "/dialogs/objects/expand_to_layer";
    prefs->setBool(path, !prefs->getBool(path, true));
}
bool object_tree_expand_to_layer(LineaWindow*) {
    return Linea::Preferences::get()->getBool("/dialogs/objects/expand_to_layer", true);
}
void toggle_object_tree_fade_others(LineaWindow*) {
    auto prefs = Linea::Preferences::get();
    constexpr auto path = "/options/translucency_groups/value";
    prefs->setInt(path, prefs->getInt(path, 1) == 0 ? 1 : 0);
}
bool object_tree_fade_others(LineaWindow*) {
    return Linea::Preferences::get()->getInt("/options/translucency_groups/value", 1) != 0;
}
bool xml_tree_shown(LineaWindow* wnd) {
    auto dtw = wnd ? wnd->getDesktopWidget() : nullptr;
    return dtw && dtw->xmlTreeShown();
}
void toggle_home_page(LineaWindow* wnd) {
    wnd->toggleHomePage();
}
bool is_home_page_visible(LineaWindow* wnd) {
    return wnd->isHomePageVisible();
}

const Glib::ustring SECTION_VIEW = NC_("Action Section", "View");
const Glib::ustring SECTION_APP = NC_("Action Section", "Application");
QPointer<Linea::UI::AboutWidget> about_widget;

void show_about(LineaWindow* window) {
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

static auto dialog_entries = std::to_array<ActionSpec<LineaWindow*>>({
    // clang-format off
    {"open-document-properties", N_("Open Document Properties"), SECTION,
     N_("Edit properties of this document (to be saved with the document)"), "document-properties", open_document_properties,
     nullptr, nullptr, has_document},
    {"open-display-properties", N_("Open Display Properties"), SECTION,
     N_("Edit display settings of this document"), "display", open_display_properties,
     nullptr, nullptr, has_document},
    {"open-pages", N_("Open Pages"), SECTION,
     N_("Show and edit the document's pages"), "tool-pages", open_pages,
     nullptr, nullptr, has_document},
    {"open-styles", N_("Open Styles"), SECTION,
     N_("Edit the document's reusable CSS styles"), "object-stroke-style", open_styles,
     nullptr, nullptr, has_document},
    {"open-document-about", N_("Open About Document"), SECTION,
     N_("Show the document's title and metadata"), "document-metadata", open_about,
     nullptr, nullptr, has_document},
    {"open-grids", N_("Open Grids"), SECTION,
     N_("Manage the document's grids"), "show-grid", open_grids,
     nullptr, nullptr, has_document},
    {"open-guides", N_("Open Guides"), SECTION,
     N_("Manage the document's guides"), "guides", open_guides,
     nullptr, nullptr, has_document},
    {"open-symbols", N_("Open Symbols"), SECTION,
     N_("Manage the document's symbols"), "symbols", open_symbols,
     nullptr, nullptr, has_document},
    {"dialog-open-filter-gallery", N_("Open Filter Gallery"), SECTION,
     N_("Show and apply available filters"), "color-filters", open_filter_gallery},
    {"dialog-open-filter-editor", N_("Open Filter Editor"), SECTION,
     N_("Manage, edit, and apply SVG filters"), "dialog-filters", open_filter_editor_ex},
    {"dialog-open-symbols", N_("Open Stock Symbols"), SECTION,
     N_("Select symbol from a symbols palette"), "symbols", open_symbols_dialog},
    {"dialog-open-extension-gallery", N_("Open Extension Gallery"), SECTION,
     N_("Show and run available extensions"), "dialog-extensions", open_extension_gallery},
    {"dialog-open-scripting", N_("Open Script Editor"), SECTION,
     N_("Edit and run scripts"), "dialog-scripts", open_scripting},
    {"toggle-panel-docking", N_("Toggle Dialogs"), SECTION_APP,
     N_("Dock or collapse all dialogs"), "panel-left", toggle_dialogs, dialogs_floating, nullptr, nullptr, "panel-left-2" },
    {"dialog-toggle-xml", N_("Toggle XML Tree"), SECTION_VIEW,
     N_("Switch between object tree and XML tree"), "document-metadata",
     toggle_xml_tree, xml_tree_shown, nullptr, nullptr, "go-back"},
    {"object-tree-toggle-expansion", N_("Expand or Collapse Object Tree"), SECTION_VIEW,
     N_("Expand all object tree nodes, or collapse them all if any are expanded"), "chevron-expand",
     toggle_object_tree_expansion, object_tree_any_expanded, nullptr, nullptr, "chevron-collapse"},
    {"object-tree-toggle-layers-only", N_("Show Layers Only"), SECTION_VIEW,
     N_("Show only layers and document nodes in the object tree"), "dialog-layers",
     toggle_object_tree_layers_only, object_tree_layers_only},
    {"object-tree-toggle-expand-to-layer", N_("Track Selected Elements"), SECTION_VIEW,
     N_("Expand the object tree to reveal selected objects"), nullptr,
     toggle_object_tree_expand_to_layer, object_tree_expand_to_layer},
    {"object-tree-toggle-fade-others", N_("Editing Group Fades Others"), SECTION_VIEW,
     N_("Fade objects outside the group being edited"), nullptr,
     toggle_object_tree_fade_others, object_tree_fade_others},
    {"toggle-home-page", N_("Toggle Home Page"), SECTION_APP,
     N_("Toggle the home page with recent files, templates, and crash recovery"), "home", toggle_home_page, is_home_page_visible, nullptr, nullptr, "home-2"},
    {"about-linea", N_("About Linea"), SECTION_APP,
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
