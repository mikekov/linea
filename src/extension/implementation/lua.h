// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef LINEA_EXTENSION_IMPLEMENTATION_LUA_H
#define LINEA_EXTENSION_IMPLEMENTATION_LUA_H

#include <string>

#include "script.h"

namespace Linea::Extension::Implementation {

/**
 * Implementation for extensions run by Linea's embedded Lua interpreter.
 */
class Lua : public Script {
public:
    bool load(Linea::Extension::Extension* module) override;
    void unload(Linea::Extension::Extension* module) override;
    bool cancelProcessing() override;
    void effect(
        Linea::Extension::Effect* module, ExecutionEnv* executionEnv, SPDesktop* desktop,
        ImplementationDocumentCache* docCache) override;
    void effect(
        Linea::Extension::Effect* module, ExecutionEnv* executionEnv,
        SPDocument* document) override;

private:
    std::string _script;
};

} // namespace Linea::Extension::Implementation

#endif // LINEA_EXTENSION_IMPLEMENTATION_LUA_H
