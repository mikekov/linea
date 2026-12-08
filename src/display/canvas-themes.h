// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * CanvasThemes — predefined canvas colors loaded from canvas-themes.css.
 *
 * The .light/.dark blocks in share/ui/resources/canvas-themes.css fill the
 * fields below; missing or unparsable entries stay red.
 * Used when the document's canvas-theme is Light or Dark; Custom ignores
 * these and uses the document's own color attributes.
 */

#ifndef INKSCAPE_DISPLAY_CANVAS_THEMES_H
#define INKSCAPE_DISPLAY_CANVAS_THEMES_H

#include "colors/color.h"

enum class CanvasTheme;

namespace Inkscape {

/**
 * Colors for one canvas theme.
 */
struct CanvasThemeColors {
    // Red = invalid: signals a missing/unparsable key in canvas-themes.css
    Colors::Color page = Colors::Color::rgb(0xff0000);
    Colors::Color border = Colors::Color::rgb(0xff0000);
    Colors::Color desk = Colors::Color::rgb(0xff0000);
    Colors::Color grid = Colors::Color::rgb(0xff0000);
    Colors::Color guide = Colors::Color::rgb(0xff0000);
    Colors::Color guideHi = Colors::Color::rgb(0xff0000);
};

/**
 * Return the parsed colors for a predefined canvas theme.
 * CanvasTheme::Custom returns the Light set; callers should only use
 * this for Light/Dark themes.
 */
const CanvasThemeColors& canvasThemeColors(CanvasTheme theme);

} // namespace Inkscape

#endif // INKSCAPE_DISPLAY_CANVAS_THEMES_H
