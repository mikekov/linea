// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * TODO: insert short description here
 *//*
 * Authors: see git history
 *
 * Copyright (C) 2018 Authors
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "xml/rebase-hrefs.h"

#include <glibmm/convert.h>
#include <glibmm/miscutils.h>
#include <glibmm/uriutils.h>
#include <glibmm/utility.h>

#include "../document.h" /* Unfortunately there's a separate xml/document.h. */
#include "io/dir-util.h"
#include "io/sys.h"
#include "object/sp-object.h"
#include "object/uri.h"
#include "streq.h"
#include "xml/href-attribute-helper.h"
#include "xml/node.h"
#include "xml/repr.h"

using Inkscape::XML::AttributeRecord;
using Inkscape::XML::AttributeVector;

/**
 * Determine if a href needs rebasing.
 */
static bool href_needs_rebasing(const char* href) {
    // RFC 3986 defines empty string relative URL as referring to the
    // containing document, rather than referring to the base URI.
    if (!href[0] || href[0] == '#') {
        return false;
    }

    // skip document-local queries
    if (href[0] == '?') {
        return false;
    }

    // skip absolute-path and network-path references
    if (href[0] == '/') {
        return false;
    }

    // Don't change non-file URIs (like data or http)
    auto scheme = Glib::make_unique_ptr_gfree(g_uri_parse_scheme(href));
    return !scheme || g_str_equal(scheme.get(), "file");
}

AttributeVector Inkscape::XML::rebase_href_attrs(const gchar* const old_abs_base, const gchar* const new_abs_base,
                                                 const AttributeVector& attributes) {
    using Inkscape::Util::share_string;

    auto ret = attributes; // copy

    if (old_abs_base == new_abs_base) {
        return ret;
    }

    static const GQuark href_key = g_quark_from_static_string("href");
    static const GQuark xlink_href_key = g_quark_from_static_string("xlink:href");
    static const GQuark absref_key = g_quark_from_static_string("sodipodi:absref");

    const auto find_record = [&ret](const GQuark key) {
        return find_if(ret.begin(), ret.end(), [key](const auto& attr) { return attr.key == key; });
    };

    auto href_it = find_record(href_key);
    if (href_it == ret.end()) {
        href_it = find_record(xlink_href_key);
    }
    if (href_it == ret.end() || !href_needs_rebasing(href_it->value.pointer())) {
        return ret;
    }

    auto uri = URI::from_href_and_basedir(href_it->value.pointer(), old_abs_base);
    if (!uri.getPath()) {
        // URI parsing failed
        return ret;
    }

    std::string abs_href;
    try {
        abs_href = uri.toNativeFilename();
    } catch (const Glib::ConvertError&) {
        return ret;
    }

    auto absref_it = find_record(absref_key);
    if (absref_it != ret.end()) {
        if (g_file_test(abs_href.c_str(), G_FILE_TEST_EXISTS)) {
            if (!streq(abs_href.c_str(), absref_it->value.pointer())) {
                absref_it->value = share_string(abs_href.c_str());
            }
        } else if (g_file_test(absref_it->value.pointer(), G_FILE_TEST_EXISTS)) {
            uri = URI::from_native_filename(absref_it->value.pointer());
        }
    }

    std::string baseuri;
    if (new_abs_base && new_abs_base[0]) {
        baseuri = URI::from_dirname(new_abs_base).str();
    }

    auto new_href = uri.str(baseuri.c_str());
    href_it->value = share_string(new_href.c_str());

    return ret;
}

static void rebase_image_href(Inkscape::XML::Node* ir, const std::string& old_base_url_str,
                              const std::string& new_base_url_str, const bool spns) {
    using Inkscape::URI;

    auto [href_key, href_cstr] = Inkscape::getHrefAttribute(*ir);
    if (!href_cstr) {
        return;
    }

    if (!href_needs_rebasing(href_cstr)) {
        return;
    }

    // make absolute
    URI url;
    try {
        url = URI(href_cstr, old_base_url_str.c_str());
    } catch (...) {
        return;
    }

    // skip non-file URLs
    if (!url.hasScheme("file")) {
        return;
    }

    std::string filename;
    try {
        filename = url.toNativeFilename();
    } catch (const Glib::ConvertError&) {
        return;
    }

    // if path doesn't exist, use sodipodi:absref
    if (!g_file_test(filename.c_str(), G_FILE_TEST_EXISTS)) {
        auto spabsref = ir->attribute("sodipodi:absref").data();
        if (spabsref && g_file_test(spabsref, G_FILE_TEST_EXISTS)) {
            url = URI::from_native_filename(spabsref);
        }
    } else if (spns) {
        ir->setAttributeOrRemoveIfEmpty("sodipodi:absref", filename);
    }

    if (!spns) {
        ir->removeAttribute("sodipodi:absref");
    }

    auto href_str = url.str(new_base_url_str.c_str());
    href_str = Inkscape::uri_to_iri(href_str.c_str());

    ir->setAttribute(href_key, href_str);
}

void Inkscape::XML::rebase_hrefs(Inkscape::XML::Node* rootxml, const gchar* const old_base, const gchar* const new_base,
                                 const bool spns) {
    static const GQuark code_svg_image = g_quark_from_static_string("svg:image");
    static const GQuark code_svg_use = g_quark_from_static_string("svg:use");

    using Inkscape::URI;

    std::string old_base_url_str = URI::from_dirname(old_base).str();
    std::string new_base_url_str;

    if (new_base) {
        new_base_url_str = URI::from_dirname(new_base).str();
    }
    sp_repr_visit_descendants(rootxml, [&](Inkscape::XML::Node* ir) {
        if (ir->code() == code_svg_image) {
            rebase_image_href(ir, old_base_url_str, new_base_url_str, spns);
        } else if (ir->code() == code_svg_use) {
            rebase_image_href(ir, old_base_url_str, new_base_url_str, false);
        }
        return true;
    });
}

void Inkscape::XML::rebase_hrefs(SPDocument* const doc, const gchar* const new_base, const bool spns) {
    rebase_hrefs(doc->getReprRoot(), doc->getDocumentBase(), new_base, spns);
    doc->setDocumentBase(new_base);
}

// vi: set autoindent shiftwidth=4 tabstop=8 filetype=cpp expandtab softtabstop=4 fileencoding=utf-8 textwidth=99 :
