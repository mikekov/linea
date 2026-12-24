// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Collect templates as svg documents and express them as usable
 * templates to the user with an icon.
 *
 * Authors:
 *   Martin Owens <doctormo@geek-2.com>
 *
 * Copyright (C) 2022 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef EXTENSION_INTERNAL_TEMPLATE_FROM_FILE_H
#define EXTENSION_INTERNAL_TEMPLATE_FROM_FILE_H

#include <string> // for string

#include "extension/implementation/implementation.h" // for Implementation
#include "extension/template.h"                      // for Template (ptr o...

class SPDocument;
namespace Linea::XML {
class Node;
}

namespace Linea::Extension::Internal {

class TemplatePresetFile : public TemplatePreset {
public:
    TemplatePresetFile(Template* mod, const std::string& filename);

private:
    void _load_data(const Linea::XML::Node* root);
};

class TemplateFromFile : public Linea::Extension::Implementation::Implementation {
public:
    static void init();
    bool check(Linea::Extension::Extension* module) override { return true; };
    std::unique_ptr<SPDocument> new_from_template(Linea::Extension::Template* tmod) override;

    void get_template_presets(const Template* tmod, TemplatePresets& presets) const override;
};

} // namespace Linea::Extension::Internal

#endif /* EXTENSION_INTERNAL_TEMPLATE_FROM_FILE_H */
