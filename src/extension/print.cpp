// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Authors:
 *   Ted Gould <ted@gould.cx>
 *
 * Copyright (C) 2002-2004 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "print.h"

#include "implementation/implementation.h"

/* Inkscape::Extension::Print */

namespace Inkscape {
namespace Extension {

Print::Print(XML::Node* in_repr, ImplementationHolder implementation, std::string* base_directory)
    : Extension(in_repr, std::move(implementation), base_directory)
    , base(nullptr)
    , drawing(nullptr)
    , root(nullptr)
    , dkey(0) {}

Print::~Print() = default;

unsigned int Print::setup() {
    return imp->setup(this);
}

unsigned int Print::set_preview() {
    return imp->set_preview(this);
}

unsigned int Print::begin(SPDocument* doc) {
    return imp->begin(this, doc);
}

unsigned int Print::finish() {
    return imp->finish(this);
}

unsigned int Print::bind(const Geom::Affine& transform, float opacity) {
    return imp->bind(this, transform, opacity);
}

unsigned int Print::release() {
    return imp->release(this);
}

unsigned int Print::fill(const Geom::PathVector& pathv, const Geom::Affine& ctm, const SPStyle* style,
                         const Geom::OptRect& pbox, const Geom::OptRect& dbox, const Geom::OptRect& bbox) {
    return imp->fill(this, pathv, ctm, style, pbox, dbox, bbox);
}

unsigned int Print::stroke(const Geom::PathVector& pathv, const Geom::Affine& ctm, const SPStyle* style,
                           const Geom::OptRect& pbox, const Geom::OptRect& dbox, const Geom::OptRect& bbox) {
    return imp->stroke(this, pathv, ctm, style, pbox, dbox, bbox);
}

unsigned int Print::image(unsigned char* px, unsigned int w, unsigned int h, unsigned int rs,
                          const Geom::Affine& transform, const SPStyle* style) {
    return imp->image(this, px, w, h, rs, transform, style);
}

unsigned int Print::text(const char* text, const Geom::Point& p, const SPStyle* style) {
    return imp->text(this, text, p, style);
}

bool Print::textToPath() {
    return imp->textToPath(this);
}

// whether embed font in print output (EPS especially)
bool Print::fontEmbedded() {
    return imp->fontEmbedded(this);
}

} // namespace Extension
} // namespace Inkscape
