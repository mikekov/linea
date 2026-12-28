// SPDX-License-Identifier: GPL-2.0-or-later
#include "script.h"

#include <glibmm/miscutils.h>

#include "extension/db.h"
#include "extension/extension.h"
#include "xml/node.h"

namespace Linea::Extension::Implementation {

Linea::XML::Node* Script::commandNode(Linea::Extension::Extension* module) const {
    for (auto script = module->get_repr()->firstChild(); script; script = script->next()) {
        if (script->name() != INKSCAPE_EXTENSION_NS "script") {
            continue;
        }
        for (auto command = script->firstChild(); command; command = command->next()) {
            if (command->name() == INKSCAPE_EXTENSION_NS "command" && command->firstChild()) {
                return command;
            }
        }
        return nullptr;
    }
    return nullptr;
}

std::string
Script::scriptLocation(Linea::Extension::Extension* module, Linea::XML::Node* command) const {
    if (!command || !command->firstChild()) {
        return {};
    }

    const auto name = command->firstChild()->content().c_str();
    auto location = module->get_dependency_location(name);
    if (location.empty()) {
        location = Glib::build_filename(module->get_base_directory(), name);
    }
    return location;
}

bool Script::check(Linea::Extension::Extension* module) {
    if (!commandNode(module)) {
        return false;
    }

    for (auto script = module->get_repr()->firstChild(); script; script = script->next()) {
        if (script->name() != INKSCAPE_EXTENSION_NS "script") {
            continue;
        }
        for (auto child = script->firstChild(); child; child = child->next()) {
            if (child->name() == INKSCAPE_EXTENSION_NS "helper_extension" &&
                child->firstChild()) {
                const auto helper = child->firstChild()->content().data();
                if (Linea::Extension::db.get(helper) == nullptr) {
                    return false;
                }
            }
        }
        return true;
    }
    return false;
}

} // namespace Linea::Extension::Implementation
