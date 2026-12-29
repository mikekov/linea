// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef SEEN_SP_SVG_H
#define SEEN_SP_SVG_H

/*
 * SVG data parser
 *
 * Authors:
 *   Lauris Kaplinski <lauris@kaplinski.com>
 *
 * Copyright (C) 1999-2002 Lauris Kaplinski
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include <cstring>
#include <optional>
#include <string>
#include <vector>
#include <2geom/forward.h>

#include "svg/svg-length.h"

namespace Linea::SVG {
class PathString;
}

/* Generic */

/*
 * These are very-very simple:
 * - they accept everything libc strtod accepts
 * - no valid end character checking
 * Return FALSE and let val untouched on error
 */

unsigned int sp_svg_number_read_f(const char* str, float* val);
unsigned int sp_svg_number_read_d(const char* str, double* val);

/*
 * No buffer overflow checking is done, so better wrap them if needed
 */
std::string sp_svg_number_write_de(double val, unsigned int tprec, int min_exp);

/* Length */

/*
 * Parse number with optional unit specifier:
 * - for px, pt, pc, mm, cm, computed is final value according to SVG spec
 * - for em, ex, and % computed is left untouched
 * - % is divided by 100 (i.e. 100% is 1.0)
 * !isalnum check is done at the end
 * Any return value pointer can be NULL
 */

std::vector<SVGLength> sp_svg_length_list_read(const char* str);
bool parse_number_with_unit(const char* str, SVGLength::Unit& unit, double& value, double& computed, bool abs,
                            char** next = nullptr);

std::string sp_svg_length_write_with_units(const SVGLength& length);

bool sp_svg_transform_read(const char* str, Geom::Affine* transform);

std::string sp_svg_transform_write(const Geom::Affine& transform);

double sp_svg_read_percentage(const char* str, double def);

/* NB! As paths can be long, we use here dynamic string */

Geom::PathVector sp_svg_read_pathv(const char* str);
std::string sp_svg_write_path(const Geom::PathVector& p, bool normalize = false);
void sp_svg_write_path(Linea::SVG::PathString& str, const Geom::PathVector& p, bool normalize = false);
std::string sp_svg_write_path(const Geom::Path& p);

/* Scale the coordinates in an SVG "d" path string or a "points" list per
   axis, rounding the converted values to a sane decimal precision. The
   rewrite preserves the original text: command letters, separators and
   non-coordinate arguments (arc rotation/flags) are copied verbatim.
   Returns std::nullopt for null input; sp_svg_scale_points also returns
   std::nullopt for empty input or a trailing lone coordinate. */
std::optional<std::string> sp_svg_scale_path_data(const char* str, const Geom::Scale& scale);
std::optional<std::string> sp_svg_scale_points(const char* str, const Geom::Scale& scale);

#endif // SEEN_SP_SVG_H
