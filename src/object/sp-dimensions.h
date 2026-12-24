// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef SP_DIMENSIONS_H__
#define SP_DIMENSIONS_H__

/*
 * dimensions helper class, common code used by root, image and others
 *
 * Authors:
 *  Shlomi Fish
 * Copyright (C) 2017 Shlomi Fish, authors
 *
 * Released under dual Expat and GNU GPL, read the file 'COPYING' for more information
 *
 */

#include "svg/svg-length.h"

namespace Linea::XML {
class Node;
} // namespace Linea::XML

class SPItemCtx;

class SPDimensions {
public:
    SVGLength x;
    SVGLength y;
    SVGLength width;
    SVGLength height;
    void calcDimsFromParentViewport(const SPItemCtx* ictx, bool assign_to_set = false,
                                    const SPDimensions* use = nullptr);
    void writeDimensions(Linea::XML::Node*) const;
};

#endif
