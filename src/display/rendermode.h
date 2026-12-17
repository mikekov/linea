// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * TODO: insert short description here
 *//*
 * Authors: see git history
 *
 * Copyright (C) 2011 Authors
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */
/*
 * RenderMode enumeration.
 *
 * Trivially public domain.
 */

#ifndef SEEN_INKSCAPE_DISPLAY_RENDERMODE_H
#define SEEN_INKSCAPE_DISPLAY_RENDERMODE_H

namespace Inkscape {

// How the drawing renders its primary content. Mutually exclusive.
enum class RenderMode { NORMAL, OUTLINE };

// Orthogonal modifiers of the NORMAL render pass. Ignored when the render mode is OUTLINE.
enum class RenderModifier : unsigned {
    NONE = 0,
    NO_FILTERS = 1 << 0,       // Do not render filters (for speed).
    VISIBLE_HAIRLINES = 1 << 1 // Ensure all strokes are displayed on screen as at least 1 pixel wide.
};

constexpr RenderModifier operator | (RenderModifier a, RenderModifier b) {
    return static_cast<RenderModifier>(static_cast<unsigned>(a) | static_cast<unsigned>(b));
}
constexpr unsigned operator & (RenderModifier a, RenderModifier b) {
    return static_cast<unsigned>(a) & static_cast<unsigned>(b);
}
constexpr RenderModifier& operator |= (RenderModifier& a, RenderModifier b) {
    return a = a | b;
}
constexpr RenderModifier operator ^ (RenderModifier a, RenderModifier b) {
    return static_cast<RenderModifier>(static_cast<unsigned>(a) ^ static_cast<unsigned>(b));
}
constexpr RenderModifier& operator ^= (RenderModifier& a, RenderModifier b) {
    return a = a ^ b;
}

enum class SplitMode { NORMAL, SPLIT, XRAY, size };

enum class SplitDirection {
    NONE,
    NORTH,
    EAST,
    SOUTH,
    WEST,
    HORIZONTAL, // Only used when hovering
    VERTICAL    // Only used when hovering
};

enum class ColorMode { NORMAL, GRAYSCALE, PRINT_COLORS_PREVIEW };

} // Namespace Inkscape

#endif
