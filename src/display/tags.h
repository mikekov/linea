// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Author: PBS <pbs3141@gmail.com>
 * Copyright (C) 2022 Authors
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef LINEA_DRAWINGITEM_TAGS_H
#define LINEA_DRAWINGITEM_TAGS_H

#include "util/cast.h"

// clang-format off

// Class hierarchy structure

#define DRAWINGITEM_HIERARCHY_DATA(X)\
X(DrawingItem,\
    X(DrawingShape)\
    X(DrawingImage)\
    X(DrawingGroup,\
        X(DrawingPattern)\
        X(DrawingText)\
    )\
    X(DrawingGlyphs)\
)

namespace Linea {

// Forward declarations

#define X(n, ...) class n; __VA_ARGS__
DRAWINGITEM_HIERARCHY_DATA(X)
#undef X

// Tag generation

enum class DrawingItemTag : int
{
    #define X(n, ...) n##_first, __VA_ARGS__ n##_tmp, n##_last = n##_tmp - 1,
    DRAWINGITEM_HIERARCHY_DATA(X)
    #undef X
};

} // namespace Linea

// Tag specialization

#define X(n, ...) template <> inline constexpr int first_tag<Linea::n> = static_cast<int>(Linea::DrawingItemTag::n##_first); __VA_ARGS__
DRAWINGITEM_HIERARCHY_DATA(X)
#undef X

#define X(n, ...) template <> inline constexpr int last_tag<Linea::n> = static_cast<int>(Linea::DrawingItemTag::n##_last); __VA_ARGS__
DRAWINGITEM_HIERARCHY_DATA(X)
#undef X

#undef DRAWINGITEM_HIERARCHY_DATA

// clang-format on

#endif // LINEA_DRAWINGITEM_TAGS_H
