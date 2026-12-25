// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * SVG <polyline> implementation
 *
 * Authors:
 *   Lauris Kaplinski <lauris@kaplinski.com>
 *   Abhishek Sharma
 *   Jon A. Cruz <jon@joncruz.org>
 *
 * Copyright (C) 1999-2002 Lauris Kaplinski
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "sp-polyline.h"

#include <glibmm/i18n.h>

#include "attributes.h"       // for SPAttr
#include "object/sp-object.h" // for SP_OBJECT_WRITE_BUILD
#include "object/sp-shape.h"  // for SPShape
#include "sp-polygon.h"       // for sp_poly_parse_curve
#include "xml/document.h"     // for Document
#include "xml/node.h"         // for Node

class SPDocument;

SPPolyLine::SPPolyLine()
    : SPShape() {}

SPPolyLine::~SPPolyLine() = default;

void SPPolyLine::build(SPDocument* document, Linea::XML::Node* repr) {
    SPShape::build(document, repr);

    this->readAttr(SPAttr::POINTS);
}

void SPPolyLine::set(SPAttr key, const gchar* value) {
    switch (key) {
        case SPAttr::POINTS:
            if (value) {
                setCurve(sp_poly_parse_curve(value).value_or(Geom::Path{}));
            }
            break;
        default:
            SPShape::set(key, value);
            break;
    }
}

Linea::XML::Node* SPPolyLine::write(Linea::XML::Document* xml_doc, Linea::XML::Node* repr, guint flags) {
    if ((flags & SP_OBJECT_WRITE_BUILD) && !repr) {
        repr = xml_doc->createElement("svg:polyline");
    }

    if (repr != this->getRepr()) {
        repr->mergeFrom(this->getRepr(), "id");
    }

    SPShape::write(xml_doc, repr, flags);

    return repr;
}

Linea::Util::NullableString SPPolyLine::typeName() const {
    return "path";
}

gchar* SPPolyLine::description() const {
    return g_strdup(_("<b>Polyline</b>"));
}
