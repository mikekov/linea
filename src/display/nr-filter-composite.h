// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef SEEN_NR_FILTER_COMPOSITE_H
#define SEEN_NR_FILTER_COMPOSITE_H

/*
 * feComposite filter effect renderer
 *
 * Authors:
 *   Niko Kiirala <niko@kiirala.com>
 *
 * Copyright (C) 2007 authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "display/nr-filter-primitive.h"
#include "display/nr-filter-slot.h"
#include "display/nr-filter-units.h"
#include "object/filters/composite.h"

namespace Inkscape {
namespace Filters {

class FilterComposite : public FilterPrimitive {
public:
    FilterComposite();
    ~FilterComposite() override;

    void render_cairo(FilterSlot&) const override;
    bool can_handle_affine(const Geom::Affine&) const override;
    double complexity(const Geom::Affine& ctm) const override;

    void set_input(int input) override;
    void set_input(int input, int slot) override;

    void set_operator(FeCompositeOperator op);
    void set_arithmetic(double k1, double k2, double k3, double k4);

    Glib::ustring name() const override { return Glib::ustring("Composite"); }

private:
    FeCompositeOperator op;
    double k1, k2, k3, k4;
    int _input2;
};

} // namespace Filters
} // namespace Inkscape

#endif // SEEN_NR_FILTER_COMPOSITE_H
