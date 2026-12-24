// SPDX-License-Identifier: GPL-2.0-or-later
/** \file
 * A few non-inline functions of the C facade to Linea::XML::Node.
 */

/*
 * Authors:
 *   Lauris Kaplinski <lauris@kaplinski.com>
 *   MenTaLguY <mental@rydia.net>
 *
 * Copyright (C) 1999-2003 authors
 * Copyright (C) 2000-2002 Ximian, Inc.
 * g++ port Copyright (C) 2003 Nathan Hurst
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#define noREPR_VERBOSE

#include "xml/repr.h"

#include <cstring>

#include "xml/comment-node.h"
#include "xml/element-node.h"
#include "xml/simple-document.h"
#include "xml/text-node.h"

using Linea::Util::share_string;

/// Returns new document having as first child a node named rootname.
Linea::XML::Document* sp_repr_document_new(const char* rootname) {
    Linea::XML::Document* doc = new Linea::XML::SimpleDocument();
    if (!strcmp(rootname, "svg:svg")) {
        doc->setAttribute("version", "1.0");
        doc->setAttribute("standalone", "no");
        // Linea::XML::Node *comment = doc->createComment(" Created with Inkscape (http://www.inkscape.org/) ");
        Linea::XML::Node* comment = doc->createComment(" Created with Linea ");
        doc->appendChild(comment);
        Linea::GC::release(comment);
    }

    Linea::XML::Node* root = doc->createElement(rootname);
    doc->appendChild(root);
    Linea::GC::release(root);

    return doc;
}
