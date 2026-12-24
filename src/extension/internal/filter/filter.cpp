// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Authors:
 *   Ted Gould <ted@gould.cx>
 *
 * Copyright (C) 2008 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "filter.h"

#include "desktop.h"
#include "document.h"
#include "extension/effect.h"
#include "extension/extension.h"
#include "extension/system.h"
#include "object/sp-defs.h"
#include "selection.h"
#include "style.h"
#include "xml/attribute-record.h"
#include "xml/repr.h"
#include "xml/simple-node.h"

namespace Inkscape {
namespace Extension {
namespace Internal {
namespace Filter {

Filter::Filter()
    : Inkscape::Extension::Implementation::Implementation()
    , _filter(nullptr) {
    return;
}

Filter::Filter(const gchar* filter)
    : Inkscape::Extension::Implementation::Implementation()
    , _filter(filter) {
    return;
}

Filter::~Filter() {
    if (_filter != nullptr) {
        _filter = nullptr;
    }

    return;
}

bool Filter::load(Inkscape::Extension::Extension* /*module*/) {
    return true;
}

Inkscape::Extension::Implementation::ImplementationDocumentCache*
Filter::newDocCache(Inkscape::Extension::Extension* /*ext*/, SPDesktop* /*desktop*/) {
    return nullptr;
}

const gchar* Filter::get_filter_text(Inkscape::Extension::Extension* /*ext*/) {
    return _filter;
}

Inkscape::XML::Document* Filter::get_filter(Inkscape::Extension::Extension* ext) {
    const gchar* filter = get_filter_text(ext);
    return sp_repr_read_mem(filter, strlen(filter), nullptr);
}

void merge_filters(Inkscape::XML::Node* to, Inkscape::XML::Node* from, Inkscape::XML::Document* doc,
                   const gchar* srcGraphic = nullptr, const gchar* srcGraphicAlpha = nullptr) {
    if (from == nullptr) return;

    // copy attributes
    for (const auto& iter : from->attributeList()) {
        const gchar* attr = g_quark_to_string(iter.key);

        if (!strcmp(attr, "id")) continue; // nope, don't copy that one!
        to->setAttribute(attr, from->attribute(attr).data());

        if (!strcmp(attr, "in") || !strcmp(attr, "in2") || !strcmp(attr, "in3")) {
            if (srcGraphic != nullptr && from->attribute(attr) == "SourceGraphic") {
                to->setAttribute(attr, srcGraphic);
            }

            if (srcGraphicAlpha != nullptr && from->attribute(attr) == "SourceAlpha") {
                to->setAttribute(attr, srcGraphicAlpha);
            }
        }
    }

    // for each child call recursively
    for (Inkscape::XML::Node* from_child = from->firstChild(); from_child != nullptr; from_child = from_child->next()) {
        Glib::ustring name = "svg:";
        name += from_child->name();

        Inkscape::XML::Node* to_child = doc->createElement(name.c_str());
        to->appendChild(to_child);
        merge_filters(to_child, from_child, doc, srcGraphic, srcGraphicAlpha);

        if (from_child == from->firstChild() && !strcmp("filter", from->name()) && srcGraphic != nullptr &&
            to_child->attribute("in").missing()) {
            to_child->setAttribute("in", srcGraphic);
        }
        Inkscape::GC::release(to_child);
    }
}

void create_and_apply_filter(SPItem* item, Inkscape::XML::Document* filterdoc, const char* uid) {
    if (!item) return;

    Inkscape::XML::Node* node = item->getRepr();
    auto document = item->document;
    Inkscape::XML::Document* xmldoc = document->getReprDoc();
    Inkscape::XML::Node* defsrepr = document->getDefs()->getRepr();
    Inkscape::XML::Node* newfilterroot = xmldoc->createElement("svg:filter");
    merge_filters(newfilterroot, filterdoc->root(), xmldoc);
    // Tag the element with the effect that produced it, after the merge so
    // the stamp wins over any uid the filter source may carry.
    if (uid && *uid) {
        newfilterroot->setAttribute("inkscape:uid", uid);
    }
    defsrepr->appendChild(newfilterroot);
    document->resources_changed_signals[g_quark_from_string("filter")].emit();

    Glib::ustring url = "url(#";
    url += newfilterroot->attribute("id").c_str();
    url += ")";
    Inkscape::GC::release(newfilterroot);

    // Append to the item's filter list rather than replacing it: each
    // applied effect stays its own <filter> element and can be edited,
    // reordered and removed independently.
    Glib::ustring value;
    if (item->style && item->style->filter.set) {
        for (size_t slot = 0; slot < item->style->getFilterCount(); ++slot) {
            if (auto uri = item->style->getFilterURI(slot)) {
                if (!value.empty()) {
                    value += " ";
                }
                value += uri->cssStr();
            }
        }
    }
    if (!value.empty()) {
        value += " ";
    }
    value += url;

    SPCSSAttr* css = sp_repr_css_attr(node, "style");
    sp_repr_css_set_property(css, "filter", value.c_str());
    sp_repr_css_set(node, css, "style");
}

#define FILTER_SRC_GRAPHIC "fbSourceGraphic"
#define FILTER_SRC_GRAPHIC_ALPHA "fbSourceGraphicAlpha"

void Filter::effect(Inkscape::Extension::Effect* module, ExecutionEnv* /*executionEnv*/, SPDesktop* desktop,
                    Inkscape::Extension::Implementation::ImplementationDocumentCache* /*docCache*/) {
    Inkscape::XML::Document* filterdoc = get_filter(module);
    if (!filterdoc) {
        return; // could not parse the XML source of the filter; typically parser will stderr a warning
    }

    Inkscape::Selection* selection = desktop->getSelection();

    // TODO need to properly refcount the items, at least
    auto items = selection->items_vector();

    Inkscape::XML::Document* xmldoc = desktop->doc()->getReprDoc();
    Inkscape::XML::Node* defsrepr = desktop->doc()->getDefs()->getRepr();

    for (auto spitem : items) {
        Inkscape::XML::Node* node = spitem->getRepr();

        SPCSSAttr* css = sp_repr_css_attr(node, "style");
        const gchar* filter = sp_repr_css_property(css, "filter", nullptr);

        if (!filter) {
            create_and_apply_filter(spitem, filterdoc, module->get_id());
        } else {
            //TODO: FIX IT ----------------------------------------------------------
            if (strncmp(filter, "url(#", strlen("url(#")) || filter[strlen(filter) - 1] != ')') {
                // This is not url(#id) -- we can't handle it
                continue;
            }

            gchar* lfilter = g_strndup(filter + 5, strlen(filter) - 6);
            Inkscape::XML::Node* filternode = nullptr;
            for (Inkscape::XML::Node* child = defsrepr->firstChild(); child != nullptr; child = child->next()) {
                const char* child_id = child->attribute("id").data();
                if (child_id != nullptr && !strcmp(lfilter, child_id)) {
                    filternode = child;
                    break;
                }
            }
            g_free(lfilter);

            // no filter
            if (!filternode) {
                g_warning("no assigned filter found!");
                continue;
            }

            if (!filternode->lastChild()) {
                // empty filter, we insert
                merge_filters(filternode, filterdoc->root(), xmldoc);
            } else {
                // existing filter, we merge
                filternode->lastChild()->setAttribute("result", FILTER_SRC_GRAPHIC);
                Inkscape::XML::Node* alpha = xmldoc->createElement("svg:feColorMatrix");
                alpha->setAttribute("result", FILTER_SRC_GRAPHIC_ALPHA);
                alpha->setAttribute("in", FILTER_SRC_GRAPHIC); // not required, but we're being explicit
                alpha->setAttribute("values", "0 0 0 -1 0 0 0 0 -1 0 0 0 0 -1 0 0 0 0 1 0");

                filternode->appendChild(alpha);

                merge_filters(filternode, filterdoc->root(), xmldoc, FILTER_SRC_GRAPHIC, FILTER_SRC_GRAPHIC_ALPHA);

                Inkscape::GC::release(alpha);
            }
        }
    }
}

#include "extension/internal/clear-n_.h"

void Filter::filter_init(const gchar* id, const gchar* name, const gchar* submenu, const gchar* tip,
                         const gchar* filter) {
    // clang-format off
    gchar * xml_str = g_strdup_printf(
        "<inkscape-extension xmlns=\"" INKSCAPE_EXTENSION_URI "\">\n"
        "<name>%s</name>\n"
        "<id>org.inkscape.effect.filter.%s</id>\n"
        "<effect>\n"
        "<object-type>all</object-type>\n"
        "<effects-menu>\n"
        "<submenu name=\"" N_("Filters") "\" />\n"
        "<submenu name=\"%s\"/>\n"
        "</effects-menu>\n"
        "<menu-tip>%s</menu-tip>\n"
        "</effect>\n"
        "</inkscape-extension>\n", name, id, submenu, tip);
    // clang-format on
    Inkscape::Extension::build_from_mem(xml_str, std::make_unique<Filter>(filter));
    g_free(xml_str);
    return;
}

bool Filter::apply_filter(Inkscape::Extension::Effect* module, SPItem* item) {
    if (!item) return false;

    Inkscape::XML::Document* filterdoc = get_filter(module);
    if (!filterdoc) return false;

    create_and_apply_filter(item, filterdoc, module->get_id());
    return true;
}

}; /* namespace Filter */
}; /* namespace Internal */
}; /* namespace Extension */
}; /* namespace Inkscape */
