// SPDX-License-Identifier: GPL-2.0-or-later
//
// Created by Michael Kowalski on 11/1/25.
//

#ifndef LINEA_UI_WIDGET_PAINT_ENUMS_H
#define LINEA_UI_WIDGET_PAINT_ENUMS_H

#include <QString>
#include <optional>
#include <string>

class SPIPaint;

namespace Linea::UI {

enum class PaintMode {
    Solid,
    LegacySwatch, // this is a single stop gradient pretenting to be a swatch
    CssSwatch,    // this is a CSS variable that defines a color
    Gradient,
    Mesh,
    Pattern,
    Hatch,
    Derived,
    None, // set to no paint
};

// Different ways paint can be inherited:
enum class PaintDerivedMode {
    Unset,         // paint is not set (inherited implicitly)
    Inherit,       // paint is set to 'inherit' keyword (inherited explicitly)
    ContextFill,   // context-fill (markers and clones; inherited from context element)
    ContextStroke, // context-stroke
    CurrentColor,  // currentColor (inherited from "color" property)
};

// Take inherited paint mode and return corresponding CSS string
std::string get_inherited_paint_css_mode(PaintDerivedMode mode);

// Examine 'paint' and return mode that describes how it is to be derived/inherited.
// For paint servers and solid color the return is empty.
std::optional<PaintDerivedMode> get_inherited_paint_mode(const SPIPaint& paint);

QString get_paint_mode_name(PaintMode mode);

} // namespace Linea::UI

#endif // LINEA_UI_WIDGET_PAINT_ENUMS_H
