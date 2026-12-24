// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef LINEA_UI_WIDGET_CANVAS_FRAGMENT_H
#define LINEA_UI_WIDGET_CANVAS_FRAGMENT_H

#include <2geom/affine.h>
#include <2geom/int-rect.h>

namespace Linea::UI::Widget {

/// A "fragment" is a rectangle of drawn content at a specfic place.
struct Fragment {
    // The matrix the geometry was transformed with when the content was drawn.
    Geom::Affine affine;

    // The rectangle of world space where the fragment was drawn.
    Geom::IntRect rect;
};

} // namespace Linea::UI::Widget

#endif // LINEA_UI_WIDGET_CANVAS_FRAGMENT_H
