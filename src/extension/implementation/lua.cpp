// SPDX-License-Identifier: GPL-2.0-or-later
#include "lua.h"

#include <variant>
#include <glibmm/fileutils.h>
#include <glibmm/miscutils.h>

#include "desktop.h"
#include "document.h"
#include "extension/effect.h"
#include "extension/extension.h"
#include "extension/prefdialog/parameter.h"
#include "linea-application.h"
#include "script/script-engine.h"
#include "script/script-registry.h"
#include "xml/node.h"

namespace Linea::Extension::Implementation {
namespace {

Linea::Script::Engine::Parameters scriptParameters(Linea::Extension::Extension* module) {
    Linea::Script::Engine::Parameters parameters;
    for (auto parameter : module->get_parameters()) {
        auto value = parameter->value();
        if (std::holds_alternative<std::monostate>(value)) {
            continue;
        }
        if (auto text = std::get_if<std::string>(&value); text && text->empty()) {
            continue;
        }
        parameters.emplace(parameter->name(), std::move(value));
    }
    return parameters;
}

void runScript(
    const std::string& script, Linea::Extension::Extension* module, SPDocument* document) {
    if (!LineaApplication::exists()) {
        g_warning("Lua extension '%s' requires a running application", module->get_id());
        return;
    }
    auto& app = LineaApplication::instance();
    if (!document || app.get_active_document() != document) {
        g_warning("Lua extension '%s' can only modify the active document", module->get_id());
        return;
    }

    std::string text;
    try {
        text = Glib::file_get_contents(script);
    } catch (const Glib::Error& error) {
        g_warning(
            "Lua extension '%s' failed to read '%s': %s", module->get_id(), script.c_str(),
            error.what());
        return;
    }

    module->set_environment(document);
    const auto error = app.scriptEngine().evaluate(
        Linea::Script::Source{script, std::move(text)},
        [](std::string_view output) {
            g_message("%.*s", static_cast<int>(output.size()), output.data());
        },
        {}, scriptParameters(module));
    if (!error.message.empty()) {
        g_warning("Lua extension '%s' failed: %s", module->get_id(), error.message.c_str());
    }
}

} // namespace

bool Lua::load(Linea::Extension::Extension* module) {
    if (module->loaded()) {
        return true;
    }

    _script = scriptLocation(module, commandNode(module));
    return !_script.empty() && Glib::file_test(_script, Glib::FileTest::IS_REGULAR);
}

void Lua::unload(Linea::Extension::Extension*) {
    _script.clear();
}

bool Lua::cancelProcessing() {
    if (LineaApplication::exists()) {
        LineaApplication::instance().scriptEngine().abort();
    }
    return true;
}

void Lua::effect(
    Linea::Extension::Effect* module, ExecutionEnv*, SPDesktop* desktop,
    ImplementationDocumentCache*) {
    if (!desktop) {
        g_warning("Lua extension '%s' requires a desktop", module->get_id());
        return;
    }
    runScript(_script, module, desktop->getDocument());
}

void Lua::effect(Linea::Extension::Effect* module, ExecutionEnv*, SPDocument* document) {
    runScript(_script, module, document);
}

} // namespace Linea::Extension::Implementation
