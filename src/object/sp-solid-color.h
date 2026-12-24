// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef SEEN_SP_SOLIDCOLOR_H
#define SEEN_SP_SOLIDCOLOR_H

/** \file
 * SPSolidColor: SVG <solidColor> implementation.
 */
/*
 * Authors: Tavmjong Bah
 * Copyright (C) 2012 Tavmjong Bah
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "sp-paint-server.h"

typedef struct _cairo cairo_t;
typedef struct _cairo_pattern cairo_pattern_t;

/** Gradient SolidColor. */
class SPSolidColor final : public SPPaintServer {
public:
    SPSolidColor();
    ~SPSolidColor() override;
    int tag() const override { return tag_of<decltype(*this)>; }

    PaintServerType getPaintType() const override { return PaintServerType::SOLID_COLOR; }
    const Linea::Colors::Color getSolidColor() const override;

    void update(SPCtx* ctx, guint flags) override;

protected:
    void build(SPDocument* doc, Linea::XML::Node* repr) override;
    void set(SPAttr key, const char* value) override;
    Linea::XML::Node* write(Linea::XML::Document* doc, Linea::XML::Node* repr, unsigned int flags) override;
};

#endif /* !SEEN_SP_SOLIDCOLOR_H */
