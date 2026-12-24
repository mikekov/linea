// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Authors:
 *   Ted Gould <ted@gould.cx>
 *
 * Copyright (C) 2006 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "patheffect.h"

#include <glib.h> // for gchar, g_strfreev, g_strsplit

#include "db.h"                  // for DB, db
#include "document.h"            // for SPDocument
#include "extension/extension.h" // for Extension
#include "extension/implementation/implementation.h"
#include "object/sp-defs.h" // for SPDefs
#include "xml/node.h"       // for Node
#include "xml/repr.h"       // for sp_repr_lookup_child

namespace Linea::Extension {

PathEffect::PathEffect(Linea::XML::Node* in_repr, ImplementationHolder implementation, std::string* base_directory)
    : Extension(in_repr, std::move(implementation), base_directory) {}

PathEffect::~PathEffect() = default;

void PathEffect::processPath(SPDocument* /*doc*/, Linea::XML::Node* /*path*/, Linea::XML::Node* /*def*/) {}

void PathEffect::processPathEffects(SPDocument* doc, Linea::XML::Node* path) {
    const gchar* patheffectlist = path->attribute("inkscape:path-effects").data();
    if (patheffectlist == nullptr) return;

    gchar** patheffects = g_strsplit(patheffectlist, ";", 128);
    Linea::XML::Node* defs = doc->getDefs()->getRepr();

    for (int i = 0; (i < 128) && (patheffects[i] != nullptr); i++) {
        gchar* patheffect = patheffects[i];

        // This is weird, they should all be references... but anyway
        if (patheffect[0] != '#') continue;

        Linea::XML::Node* prefs = sp_repr_lookup_child(defs, "id", &(patheffect[1]));
        if (prefs == nullptr) {
            continue;
        }

        const gchar* ext_id = prefs->attribute("extension").data();
        if (ext_id == nullptr) {
            continue;
        }

        Linea::Extension::PathEffect* peffect;
        peffect = dynamic_cast<Linea::Extension::PathEffect*>(Linea::Extension::db.get(ext_id));
        if (peffect != nullptr) {
            peffect->processPath(doc, path, prefs);
        }
    }

    g_strfreev(patheffects);
    return;
}

} // namespace Linea::Extension
