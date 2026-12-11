// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * Boolean operations.
 *//*
 * Authors: see git history
 *
 * Copyright (C) 2018 Authors
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */
#ifndef PATH_BOOLOP_H
#define PATH_BOOLOP_H

#include <vector>
#include <2geom/forward.h>

#include "livarot/LivarotDefs.h" // FillRule, BooleanOp

/// Flatten a pathvector according to the given fill rule.
Geom::PathVector flattened(const Geom::PathVector& pathv, FillRule fill_rule);
void flatten(Geom::PathVector& pathv, FillRule fill_rule);

/// Cut a pathvector along a collection of lines into several smaller pathvectors.
std::vector<Geom::PathVector> pathvector_cut(const Geom::PathVector& pathv, const Geom::PathVector& lines);

/// Perform a boolean operation on two pathvectors.
Geom::PathVector sp_pathvector_boolop(const Geom::PathVector& pathva, const Geom::PathVector& pathvb, BooleanOp bop,
                                      FillRule fra, FillRule frb);

#endif // PATH_BOOLOP_H
