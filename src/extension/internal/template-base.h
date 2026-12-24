// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * A base template generator used by internal template types.
 *
 * Authors:
 *   Martin Owens <doctormo@geek-2.com>
 *
 * Copyright (C) 2022 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef EXTENSION_INTERNAL_TEMPLATE_BASE_H
#define EXTENSION_INTERNAL_TEMPLATE_BASE_H

#include <2geom/point.h>

#include "extension/implementation/implementation.h"

namespace Linea::Util {
class Unit;
}

namespace Linea::Extension::Internal {

class TemplateBase : public Linea::Extension::Implementation::Implementation {
public:
    bool check(Linea::Extension::Extension* module) override { return true; }

    std::unique_ptr<SPDocument> new_from_template(Linea::Extension::Template* tmod) override;
    void resize_to_template(Linea::Extension::Template* tmod, SPDocument* doc, SPPage* page) override;
    bool match_template_size(Linea::Extension::Template* tmod, double width, double height) override;

protected:
    virtual Geom::Point get_template_size(Linea::Extension::Template* tmod) const;
    virtual Geom::Point get_template_size(Linea::Extension::Template* tmod, const Util::Unit* unit) const;
    virtual const Util::Unit* get_template_unit(Linea::Extension::Template* tmod) const;
};

} // namespace Linea::Extension::Internal

#endif /* EXTENSION_INTERNAL_TEMPLATE_BASE_H */
