// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Author:
 *   Martin Owens <doctormo@geek-2.com>
 *
 * Copyright (C) 2023 author
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef LINEA_COLORS_XML_COLOR
#define LINEA_COLORS_XML_COLOR

#include <optional>
#include <string>
#include <variant>

class SPDocument;

namespace Linea::XML {
struct Document;
}

namespace Linea::Colors {

class Color;
struct NoColor {};

// NoColor must go first for default constructor
using Paint = std::variant<NoColor, Color>;

XML::Document* paint_to_xml(const Paint& paint);
std::string paint_to_xml_string(const Paint& paint);

Paint xml_string_to_paint(const std::string& xmls, SPDocument* doc);
Paint xml_to_paint(const XML::Document* xml, SPDocument* doc);

} // namespace Linea::Colors

#endif // LINEA_COLORS_XML_COLOR
