// SPDX-License-Identifier: GPL-2.0-or-later
#include "ctrl-handle-rendering.h"

#include <cmath>
#include <iostream>
#include <mutex>
#include <unordered_map>
#include <boost/container_hash/hash.hpp>
#include <cairomm/context.h>
#include <cairomm/enums.h>
#include <2geom/pathvector.h>
#include <2geom/point.h>
#include <2geom/svg-path-parser.h>
#include <2geom/transforms.h>

#include "colors/color.h"
#include "display/cairo-utils.h"
#include "display/control/canvas-item-enums.h"

namespace Inkscape::Handles {
namespace {

void draw_darrow(Cairo::Context& cr, double size, double angle) {
    // Find points, starting from tip of one arrowhead, working clockwise.
    /*   1        4
        ╱│        │╲
       ╱ └────────┘ ╲
     0╱  2        3  ╲5
      ╲  8        7  ╱
       ╲ ┌────────┐ ╱
        ╲│9      6│╱
    */

    // Tip of arrow (0)
    double tip_x = 0.5;        // At edge, allow room for stroke.
    double tip_y = size / 2.0; // Center

    // separate pixel alignment logic for 45 deg rotations
    bool align_45 = std::abs(std::fmod(std::abs(angle), M_PI_2) - M_PI_4) < 0.01;
    if (align_45) {
        double half = size * 0.5;
        double d = half - tip_x; // length from center
        double xy = d / M_SQRT2;
        xy = half - std::round(half - xy);
        tip_x = half - xy * M_SQRT2;
    }

    // Length of arrowhead (not including stroke).
    double delta = (size - 1) / 3.5; // Use unscaled width.
    if (!align_45) {
        delta = round(delta + tip_x) - tip_x;
    }

    // Outer corner (1)
    double out_x = tip_x + delta;
    double out_y = tip_y - delta;

    // Inner corner (2)
    double in_x = out_x;
    double in_y = out_y + (delta / 2.0);
    if (!align_45) {
        in_y = std::round(in_y);
    }

    double x0 = tip_x;
    double y0 = tip_y;
    double x1 = out_x;
    double y1 = out_y;
    double x2 = in_x;
    double y2 = in_y;
    double x3 = size - in_x;
    double y3 = in_y;
    double x4 = size - out_x;
    double y4 = out_y;
    double x5 = size - tip_x;
    double y5 = tip_y;
    double x6 = size - out_x;
    double y6 = size - out_y;
    double x7 = size - in_x;
    double y7 = size - in_y;
    double x8 = in_x;
    double y8 = size - in_y;
    double x9 = out_x;
    double y9 = size - out_y;

    // Draw arrow
    cr.move_to(x0, y0);
    cr.line_to(x1, y1);
    cr.line_to(x2, y2);
    cr.line_to(x3, y3);
    cr.line_to(x4, y4);
    cr.line_to(x5, y5);
    cr.line_to(x6, y6);
    cr.line_to(x7, y7);
    cr.line_to(x8, y8);
    cr.line_to(x9, y9);
    cr.close_path();
}

void draw_carrow(Cairo::Context& cr, double size) {
    // Length of arrowhead (not including stroke).
    double delta = (size - 3) / 3.5; // Use unscaled width.

    // Tip of arrow
    double tip_x = 1.5;                        // Edge, allow room for stroke when rotated.
    delta = std::round(tip_x + delta) - tip_x; // pixel align edge between outer corners
    double tip_y = delta + 1.5;

    // Outer corner (1)
    double out_x = tip_x + delta;
    double out_y = tip_y - delta;

    // Inner corner (2)
    double in_x = out_x;
    double in_y = out_y + (delta / 2.0);

    double x0 = tip_x;
    double y0 = tip_y;
    double x1 = out_x;
    double y1 = out_y;
    double x2 = in_x;
    double y2 = in_y;
    double x3 = size - in_y; // double y3 = size - in_x;
    double x4 = size - out_y;
    double y4 = size - out_x;
    double x5 = size - tip_y;
    double y5 = size - tip_x;
    double x6 = x5 - delta;
    double y6 = y4;
    double x7 = x5 - delta / 2.0;
    double y7 = y4;
    double x8 = x1; // double y8 = y0 + delta/2.0;
    double x9 = x1;
    double y9 = y0 + delta;

    // Draw arrow
    cr.move_to(x0, y0);
    cr.line_to(x1, y1);
    cr.line_to(x2, y2);
    cr.arc(x1, y4, x3 - x2, 3.0 * M_PI / 2.0, 0);
    cr.line_to(x4, y4);
    cr.line_to(x5, y5);
    cr.line_to(x6, y6);
    cr.line_to(x7, y7);
    cr.arc_negative(x1, y4, x7 - x8, 0, 3.0 * M_PI / 2.0);
    cr.line_to(x9, y9);
    cr.close_path();
}

void draw_triangle(Cairo::Context& cr, double size) {
    // Construct a blunt arrowhead (trapezoid: a triangle whose tip is cropped
    // into a short flat side) pointing in the negative x direction. The
    // tip-to-base extent is centered on the canvas so the knot's midpoint sits
    // on the node position. The shape rotates to arbitrary angles, so its
    // corners must stay within the inscribed circle of the size x size canvas
    // to avoid clipping.
    const double s = size / 2.0;
    double len = s * 1.4;    // tip-to-base length
    double halfw = s * 0.87; // base half-width
    // Snap the flat tip side and base edge to the pixel grid (size is integral,
    // so s is a whole or half pixel) - keeps them, and the bar that sits 1px
    // past the tip side, crisp on axis-aligned tangents instead of straddling
    // pixel boundaries
    const double tipx = std::round(s - len / 2.0);
    const double basex = std::round(s + len / 2.0);
    halfw = std::round(s + halfw) - s;
    const double halft = std::round(s + halfw * 0.2) - s; // half-height of the flat tip side
    Geom::Point p1a(tipx, s - halft);                     // flat side endpoints, where the tip was
    Geom::Point p1b(tipx, s + halft);
    Geom::Point p2f(basex, s + halfw); // base corners
    Geom::Point p3f(basex, s - halfw);
    // Draw arrow
    cr.move_to(p1a[0], p1a[1]);
    cr.line_to(p3f[0], p3f[1]);
    cr.line_to(p2f[0], p2f[1]);
    cr.line_to(p1b[0], p1b[1]);
    cr.close_path();

    // Short bar just outside the flat tip side, parallel to the base, marking the
    // node position. Open subpath: stroked like the arrowhead but contributes no fill area.
    const double halfb = std::round(s + halfw * 0.6) - s;
    cr.move_to(p1a[0] - 1.0, s - halfb);
    cr.line_to(p1b[0] - 1.0, s + halfb);
}

void draw_triangle_angled(Cairo::Context& cr, double size) {
    // Construct an arrowhead (triangle) of half size.
    double s = size / 2.0;
    double wcos = s * cos(M_PI / 9);
    double hsin = s * sin(M_PI / 9);
    Geom::Point p1f(s + 1, s);
    Geom::Point p2f(s + wcos - 1, s + hsin - 1);
    Geom::Point p3f(s + wcos - 1, s - (hsin - 1));
    // Draw arrow
    cr.move_to(p1f[0], p1f[1]);
    cr.line_to(p2f[0], p2f[1]);
    cr.line_to(p3f[0], p3f[1]);
    cr.close_path();
}

void draw_pivot(Cairo::Context& cr, double size) {
    double delta4 = (size - 5) / 4.0; // Keep away from edge or will clip when rotating.
    double delta8 = delta4 / 2;

    // Line start
    double center = size / 2.0;

    cr.translate(center, center);

    double x0 = std::round(center - delta8) - center;
    double y0 = std::round(center - 2 * delta4 - delta8) - center;
    double x2 = -x0;
    double y2 = y0 + delta4;
    // clockwise starting with top left corner
    cr.move_to(x0, y0); // 0

    cr.line_to(-x0, y0);
    cr.line_to(x2, y2);
    cr.line_to(-y2, x0);
    cr.line_to(-y0, x0); // 4

    cr.line_to(-y0, -x0);
    cr.line_to(-y2, -x0);
    cr.line_to(-x0, -y2);
    cr.line_to(-x0, -y0); // 8

    cr.line_to(x0, -y0);
    cr.line_to(x0, -y2);
    cr.line_to(y2, -x0);
    cr.line_to(y0, -x0); // 12

    cr.line_to(y0, x0);
    cr.line_to(y2, x0);
    cr.line_to(-x2, y2);

    cr.close_path();

    cr.begin_new_sub_path();
    cr.arc_negative(0, 0, delta4, 0, -2 * M_PI);
}

void draw_salign(Cairo::Context& cr, double size) {
    // Triangle pointing at line.

    // Basic units.
    double delta4 = (size - 1) / 4.0; // Use unscaled width.
    double delta8 = delta4 / 2;
    if (delta8 < 2) {
        // Keep a minimum gap of at least one pixel (after stroking).
        delta8 = 2;
    }

    // Tip of triangle
    double tip_x = size / 2.0; // Center (also rotation point).
    double tip_y = size / 2.0;

    // Corner triangle position.
    double outer = std::round(size / 2.0 - delta4);

    // Outer line position
    double oline = std::round(size / 2.0 + delta4);

    // Inner line position
    double iline = std::round(size / 2.0 + delta8);

    // Draw triangle
    cr.move_to(tip_x, tip_y);
    cr.line_to(outer, outer);
    cr.line_to(size - outer, outer);
    cr.close_path();

    // Draw line
    cr.move_to(outer, iline);
    cr.line_to(size - outer, iline);
    cr.line_to(size - outer, oline);
    cr.line_to(outer, oline);
    cr.close_path();
}

void draw_calign(Cairo::Context& cr, double size) {
    // Basic units.
    double delta4 = (size - 1) / 4.0; // Use unscaled width.
    double delta8 = delta4 / 2;
    if (delta8 < 2) {
        // Keep a minimum gap of at least one pixel (after stroking).
        delta8 = 2;
    }

    // Tip of triangle
    double tip_x = std::round(size / 2.0); // Center (also rotation point).
    double tip_y = std::round(size / 2.0);

    // Corner triangle position.
    double outer = size / 2.0 - delta8 - delta4;

    // End of line positin
    double eline = std::round(size / 2.0 - delta8);

    // Outer line position
    double oline = std::round(size / 2.0 + delta4);

    // Inner line position
    // (int) cast is not strictly required for the purpose of pixel alignment, but it shifts the rounding direction
    // closer to how previous version looked
    double iline = std::round(size / 2.0 + (int)delta8);

    // Draw triangle
    cr.move_to(tip_x, tip_y);
    cr.line_to(outer, tip_y);
    cr.line_to(tip_x, outer);
    cr.close_path();

    // Draw line
    cr.move_to(iline, iline);
    cr.line_to(iline, eline);
    cr.line_to(oline, eline);
    cr.line_to(oline, oline);
    cr.line_to(eline, oline);
    cr.line_to(eline, iline);
    cr.close_path();
}

void draw_malign(Cairo::Context& cr, double size) {
    // Basic units.
    double delta4 = (size - 1) / 4.0; // Use unscaled width.
    double delta8 = delta4 / 2;
    if (delta8 < 2) {
        // Keep a minimum gap of at least one pixel (after stroking).
        delta8 = 2;
    }

    // Tip of triangle
    double tip_0 = size / 2.0;
    double tip_1 = size / 2.0 - delta8;

    double sidexy = tip_1 - std::round(tip_1 - delta4);

    // Draw triangles
    cr.move_to(tip_0, tip_1);
    cr.line_to(tip_0 - sidexy, tip_1 - sidexy);
    cr.line_to(tip_0 + sidexy, tip_1 - sidexy);
    cr.close_path();

    cr.move_to(size - tip_1, tip_0);
    cr.line_to(size - tip_1 + sidexy, tip_0 - sidexy);
    cr.line_to(size - tip_1 + sidexy, tip_0 + sidexy);
    cr.close_path();

    cr.move_to(size - tip_0, size - tip_1);
    cr.line_to(size - tip_0 + sidexy, size - tip_1 + sidexy);
    cr.line_to(size - tip_0 - sidexy, size - tip_1 + sidexy);
    cr.close_path();

    cr.move_to(tip_1, tip_0);
    cr.line_to(tip_1 - sidexy, tip_0 + sidexy);
    cr.line_to(tip_1 - sidexy, tip_0 - sidexy);
    cr.close_path();
}

void draw_circle(Cairo::Context& cr, double size, double pixel_width) {
    double center = pixel_width * 0.5;
    cr.arc(center, center, size / 2.0, 0, 2 * M_PI);
}

void draw_dotted_circle(Cairo::Context& cr, double size, double pixel_width) {
    const double center = pixel_width * 0.5;
    cr.arc(center, center, size / 2.0, 0, 2 * M_PI);
    // Dot in the middle: radius no larger than the stroke width, so the
    // stroke pass paints it solid.
    cr.begin_new_sub_path();
    cr.arc(center, center, std::max(1.0, std::round(size * 0.10)), 0, 2 * M_PI);
    cr.arc(center, center, std::max(1.0, std::round(size * 0.04)), 0, 2 * M_PI);
}

void draw_square(Cairo::Context& cr, double size) {
    cr.rectangle(0, 0, size, size);
}

void draw_rounded_square(Cairo::Context& cr, double size, double radius) {
    // Corner radius snapped to the pixel grid (size is integral).
    const double r = std::round(radius);
    cr.arc(r, r, r, M_PI, 1.5 * M_PI);            // top left
    cr.arc(size - r, r, r, -0.5 * M_PI, 0);       // top right
    cr.arc(size - r, size - r, r, 0, 0.5 * M_PI); // bottom right
    cr.arc(r, size - r, r, 0.5 * M_PI, M_PI);     // bottom left
    cr.close_path();
}

void draw_spade(Cairo::Context& cr, double size) {
    // Spade / drop silhouette: the left side is one semicircle (the two left
    // corner arcs share the same center and radius), the right side is flat
    // with slightly rounded corners, so the shape reads as a circle with a
    // squared-off right side.
    const double rl = size / 2;
    const double side = size * 0.8;
    const double rs = std::round(size * 0.1);        // right (small) corner radius
    cr.arc(rl, rl, rl, M_PI, 1.5 * M_PI);            // top left
    cr.arc(side - rs, rs, rs, -0.5 * M_PI, 0);       // top right
    cr.arc(side - rs, size - rs, rs, 0, 0.5 * M_PI); // bottom right
    cr.arc(rl, size - rl, rl, 0.5 * M_PI, M_PI);     // bottom left
    cr.close_path();
}

void draw_paddle(Cairo::Context& cr, double size) {
    // Circle with a short rounded tab sticking out on the right, drawn as a
    // single outline so no seam is stroked where the tab meets the circle.
    const double s = size / 2.0;
    const double R = s * 0.75;                         // circle radius - small enough to leave room for the tab
    const double ht = std::round(s + size * 0.12) - s; // tab half-height, snapped so its edges land on pixels
    const double xi = s + std::sqrt(R * R - ht * ht);  // where the tab edges meet the circle
    const double a = std::atan2(ht, xi - s);           // seam angle on the circle
    cr.move_to(size - ht, s - ht);
    cr.arc(size - ht, s, ht, -0.5 * M_PI, 0.5 * M_PI); // rounded cap
    cr.line_to(xi, s + ht);
    cr.arc(s, s, R, a, 2 * M_PI - a); // circle, skipping the arc hidden by the tab
    cr.close_path();
}

void draw_dotted_rounded_square(Cairo::Context& cr, double size, double radius) {
    draw_rounded_square(cr, size, radius);
    // Dot in the middle: radius no larger than the stroke width, so the
    // stroke pass paints it solid.
    const double center = size / 2.0;
    cr.begin_new_sub_path();
    cr.arc(center, center, std::max(1.0, std::round(size * 0.12)), 0, 2 * M_PI);
    cr.arc(center, center, std::max(1.0, std::round(size * 0.04)), 0, 2 * M_PI);
}

void draw_pin(Cairo::Context& cr, double size) {
    // Teardrop: a circle with a sharp tip on the right. The tip edges are
    // tangent lines from the tip to the circle, so the outline is a single
    // continuous path with no seam where they meet.
    const double s = size / 2.0;
    const double R = s * 0.8;                             // circle radius
    const double a = std::acos(R / s);                    // tangent angle from the tip
    cr.move_to(size, s);                                  // tip
    cr.line_to(s + R * std::cos(a), s + R * std::sin(a)); // lower tangent point
    cr.arc(s, s, R, a, 2 * M_PI - a);                     // circle around the left side
    cr.close_path();                                      // back to the tip
}

void draw_star(Cairo::Context& cr, double size) {
    // SVG path data for the scalloped star shape, in its own coordinate
    // system; it is scaled uniformly to fit the size x size box below.
    static const char* const path_data = "M 0 0 "
                                         "C 2.2 0 1.72 3.18 3.76 4.02 "
                                         "  5.79 4.86 7.7 2.28 9.26 3.83 "
                                         "  10.82 5.39 8.23 7.3 9.07 9.33 "
                                         "c 0.84 2.03 4.02 1.56 4.02 3.76 "
                                         "  0 2.2 -3.18 1.72 -4.02 3.76 "
                                         "  -0.84 2.03 1.74 3.94 0.19 5.5 "
                                         "C 7.7 23.91 5.79 21.32 3.76 22.16 "
                                         "  1.73 23 2.2 26.18 0 26.18 "
                                         "c -2.2 0 -1.72 -3.18 -3.76 -4.02 "
                                         "  -2.03 -0.84 -3.94 1.74 -5.5 0.19 "
                                         "  -1.56 -1.56 1.03 -3.47 0.19 -5.5 "
                                         "  -0.84 -2.03 -4.02 -1.56 -4.02 -3.76 "
                                         "  0 -2.2 3.18 -1.72 4.02 -3.76 "
                                         "  0.84 -2.03 -1.74 -3.94 -0.19 -5.5 "
                                         "  1.56 -1.56 3.47 1.03 5.5 0.19 "
                                         "C -1.73 3.18 -2.2 0 0 0 Z";

    static const Geom::PathVector pathv = Geom::parse_svg_path(path_data);
    static const Geom::Rect bbox = *pathv.boundsFast();

    if (bbox.width() <= 0 || bbox.height() <= 0) {
        return;
    }

    // Uniformly scale the path to fill the size x size box, keeping it centered.
    const double scale = std::min(size / bbox.width(), size / bbox.height());
    const double dx = (size - bbox.width() * scale) / 2.0;
    const double dy = (size - bbox.height() * scale) / 2.0;
    const Geom::Affine tr = Geom::Translate(-bbox.min()) * Geom::Scale(scale) * Geom::Translate(dx, dy);

    feed_pathvector_to_cairo(cr.cobj(), pathv * tr);
}

void draw_diamond(Cairo::Context& cr, double size) {
    cr.translate(size / 2.0, size / 2.0);
    cr.rotate(M_PI / 4);

    const double size2 = size / std::sqrt(2);
    cr.translate(-size2 / 2.0, -size2 / 2.0);
    cr.rectangle(0, 0, size2, size2);
}

void draw_cross(Cairo::Context& cr, double size) {
    cr.move_to(0, 0);
    cr.line_to(size, size);

    cr.move_to(0, size);
    cr.line_to(size, 0);
}

void draw_plus(Cairo::Context& cr, double size) {
    const double half = size / 2;

    cr.move_to(half, 0);
    cr.line_to(half, size);

    cr.move_to(0, half);
    cr.line_to(size, half);
}

// bottom/left corner
void draw_corner_bl(Cairo::Context& ctx, double size, int pass) {
    const double t = size * 0.15;
    const double h = size / 2.0;
    if (pass == 1) {
        ctx.move_to(h, 0);
        ctx.line_to(h, h);
        ctx.line_to(size, h);
    }
    if (pass == 2) {
        ctx.move_to(0, h);
        ctx.line_to(t, h);
        ctx.move_to(h, size);
        ctx.line_to(h, size - t);
    }
}

// top/right corner
void draw_corner_tr(Cairo::Context& ctx, double size, int pass) {
    const double t = size * 0.15;
    const double h = size / 2.0;
    if (pass == 1) {
        ctx.move_to(h, size);
        ctx.line_to(h, h);
        ctx.line_to(0, h);
    }
    if (pass == 2) {
        ctx.move_to(size, h);
        ctx.line_to(size - t, h);
        ctx.move_to(h, 0);
        ctx.line_to(h, t);
    }
}

void draw_cairo_path(CanvasItemCtrlShape shape, Cairo::Context& cr, double size, double width, double angle) {
    switch (shape) {
        case CANVAS_ITEM_CTRL_SHAPE_DARROW:
        case CANVAS_ITEM_CTRL_SHAPE_SARROW:
            draw_darrow(cr, size, angle);
            break;

        case CANVAS_ITEM_CTRL_SHAPE_TRIANGLE:
            draw_triangle(cr, size);
            break;

        case CANVAS_ITEM_CTRL_SHAPE_TRIANGLE_ANGLED:
            draw_triangle_angled(cr, size);
            break;

        case CANVAS_ITEM_CTRL_SHAPE_CARROW:
            draw_carrow(cr, size);
            break;

        case CANVAS_ITEM_CTRL_SHAPE_PIVOT:
            draw_pivot(cr, size);
            break;

        case CANVAS_ITEM_CTRL_SHAPE_SALIGN:
            draw_salign(cr, size);
            break;

        case CANVAS_ITEM_CTRL_SHAPE_CALIGN:
            draw_calign(cr, size);
            break;

        case CANVAS_ITEM_CTRL_SHAPE_MALIGN:
            draw_malign(cr, size);
            break;

        case CANVAS_ITEM_CTRL_SHAPE_CIRCLE:
            draw_circle(cr, size, width);
            break;

        case CANVAS_ITEM_CTRL_SHAPE_DCIRCLE:
            draw_dotted_circle(cr, size, width);
            break;

        case CANVAS_ITEM_CTRL_SHAPE_SQUARE:
            draw_square(cr, size);
            break;

        case CANVAS_ITEM_CTRL_SHAPE_RSQUARE:
            draw_rounded_square(cr, size, size * 0.22);
            break;

        case CANVAS_ITEM_CTRL_SHAPE_SPADE:
            draw_spade(cr, size);
            break;

        case CANVAS_ITEM_CTRL_SHAPE_PADDLE:
            draw_paddle(cr, size);
            break;

        case CANVAS_ITEM_CTRL_SHAPE_RSQUARE_DOT:
            draw_dotted_rounded_square(cr, size, size * 0.22);
            break;

        case CANVAS_ITEM_CTRL_SHAPE_PIN:
            draw_pin(cr, size);
            break;

        case CANVAS_ITEM_CTRL_SHAPE_STAR:
            draw_star(cr, size);
            break;

        case CANVAS_ITEM_CTRL_SHAPE_DIAMOND:
            draw_diamond(cr, size);
            break;

        case CANVAS_ITEM_CTRL_SHAPE_CROSS:
            draw_cross(cr, size);
            break;

        case CANVAS_ITEM_CTRL_SHAPE_PLUS:
            draw_plus(cr, size);
            break;

        case CANVAS_ITEM_CTRL_SHAPE_CORNER_BL:
            draw_corner_bl(cr, size, 1);
            break;

        case CANVAS_ITEM_CTRL_SHAPE_CORNER_TR:
            draw_corner_tr(cr, size, 1);
            break;

        default:
            // Shouldn't happen
            std::cerr << "Missing drawing routine for shape " << shape << std::endl;
            break;
    }
}

bool draw_cairo_path_2nd_pass(CanvasItemCtrlShape shape, Cairo::Context& cr, double size, double width, double angle) {
    switch (shape) {
        case CANVAS_ITEM_CTRL_SHAPE_CORNER_BL:
            draw_corner_bl(cr, size, 2);
            return true;

        case CANVAS_ITEM_CTRL_SHAPE_CORNER_TR:
            draw_corner_tr(cr, size, 2);
            return true;
    }

    return false;
}

std::unordered_map<RenderParams, std::shared_ptr<const Cairo::ImageSurface>> cache;
std::mutex mutex;

std::shared_ptr<const Cairo::ImageSurface> draw_uncached(const RenderParams& p) {
    const auto scale = p.device_scale;
    // to simplify pixel alignment operate in physical pixels
    float size = p.size * scale;
    float outline_width = p.outline_width * scale;
    float stroke_width = p.stroke_width * scale;

    auto effective_outline = 2 * outline_width + stroke_width;

    float total_size = 0;
    int width = 0;

    if (p.size_parity >= 0) {
        switch (p.shape) {
            case CANVAS_ITEM_CTRL_SHAPE_CIRCLE:
                // for circle edge alignment doesn't matter too much
                // it can be centered where necessary without affecting size
                total_size = effective_outline + size;
                total_size = std::ceil(0.5 * total_size + p.size_parity * 0.5 - 0.01) * 2 - p.size_parity;
                break;
            case CANVAS_ITEM_CTRL_SHAPE_PLUS:
                // plus has no infill, absorb extra size in stroke
                size = std::round(0.5 * size) * 2; // size must be even
                total_size = effective_outline + size;
                total_size = std::ceil(0.5 * total_size + p.size_parity * 0.5 - 0.01) * 2 - p.size_parity;
                stroke_width = total_size - size - 2 * outline_width;
                effective_outline = 2 * outline_width + stroke_width;
                break;
            default:
                // For most shapes the main size can be increased to achieve desired parity.
                // A bit useless for some of them like corner ones, but it shouldn't be requested when not necessary.
                total_size = effective_outline + size;
                total_size = std::floor(0.5 * total_size + p.size_parity * 0.3 + 0.8) * 2 - p.size_parity;
                size = total_size - effective_outline;
                break;
        }
    } else {
        size = std::floor(size);
        total_size = effective_outline + size;
    }
    width = static_cast<int>(std::lround(total_size));

    // operate on a physical pixel scale, to make pixel grid aligning easier to understand
    auto surface = Cairo::ImageSurface::create(Cairo::Surface::Format::ARGB32, width, width);

    auto cr = Cairo::Context(cairo_create(surface->cobj()), true);

    // align stroke to pixel grid; even width stroke needs whole coordinates, odd width needs half a pixel shift
    auto offset_stroke = [&](float stroke) {
        auto size = static_cast<int>(std::round(stroke));
        auto offset = size * 0.5;
        cr.translate(offset, offset);
    };

    cr.set_operator(Cairo::Context::Operator::SOURCE);
    cr.set_line_cap(Cairo::Context::LineCap::SQUARE);
    cr.set_line_join(Cairo::Context::LineJoin::MITER);
    // miter limit tweaked to produce sharp draw_darrow(), but blunt draw_triangle_angled() tip
    cr.set_miter_limit(2.9);

    cr.translate(width / 2.0, width / 2.0);
    cr.rotate(p.angle);
    cr.translate(-width / 2.0, -width / 2.0);

    // offset the path to make space for outline and stroke; pixel grid-fit the stroke
    offset_stroke(effective_outline);

    draw_cairo_path(p.shape, cr, size, total_size - effective_outline, p.angle);
    bool needs_2_passes = draw_cairo_path_2nd_pass(p.shape, cr, size, total_size - effective_outline, p.angle);

    // Outline.
    ink_cairo_set_source_color(cr.cobj(), Colors::Color::rgba(p.outline));
    cr.set_line_width(effective_outline);
    cr.stroke_preserve();

    // Fill.
    ink_cairo_set_source_color(cr.cobj(), Colors::Color::rgba(p.fill));
    cr.fill_preserve();

    if (needs_2_passes) {
        cr.begin_new_path();
        draw_cairo_path(p.shape, cr, size, total_size - effective_outline, p.angle);
    }

    // Stroke.
    ink_cairo_set_source_color(cr.cobj(), Colors::Color::rgba(p.stroke));
    cr.set_line_width(stroke_width);
    cr.stroke();

    if (needs_2_passes) {
        cr.begin_new_path();
        draw_cairo_path_2nd_pass(p.shape, cr, size, total_size - effective_outline, p.angle);

        auto color = Colors::Color::rgba(p.stroke);
        color.addOpacity(0.5);
        ink_cairo_set_source_color(cr.cobj(), color);
        cr.set_line_width(stroke_width);
        cr.stroke();
    }

    cairo_surface_set_device_scale(surface->cobj(), p.device_scale, p.device_scale); // No C++ API!
    return surface;
}

} // namespace

std::shared_ptr<const Cairo::ImageSurface> draw(const RenderParams& params) {
    auto lock = std::unique_lock{mutex};

    auto& surface = cache[params];

    if (!surface) {
        surface = draw_uncached(params);
    }

    return surface;
}

} // namespace Inkscape::Handles

size_t std::hash<Inkscape::Handles::RenderParams>::operator () (const Inkscape::Handles::RenderParams& params) const {
    const auto [a, b, c, d, e, f, g, h, i, j] = params;
    const auto tuple = std::make_tuple(a, b, c, d, e, f, g, h, i, j);
    return boost::hash<decltype(tuple)>{}(tuple);
}
