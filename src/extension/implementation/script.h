// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef LINEA_EXTENSION_IMPLEMENTATION_SCRIPT_H
#define LINEA_EXTENSION_IMPLEMENTATION_SCRIPT_H

#include <string>

#include "implementation.h"

namespace Linea::XML {
class Node;
}

namespace Linea::Extension::Implementation {

/**
 * Shared interface and metadata helpers for script-backed extensions.
 */
class Script : public Implementation {
public:
    bool load(Linea::Extension::Extension* module) override = 0;
    void unload(Linea::Extension::Extension* module) override = 0;
    bool check(Linea::Extension::Extension* module) override;
    void effect(
        Linea::Extension::Effect* module, ExecutionEnv* executionEnv, SPDesktop* desktop,
        ImplementationDocumentCache* docCache) override = 0;
    void effect(
        Linea::Extension::Effect* module, ExecutionEnv* executionEnv,
        SPDocument* document) override = 0;

protected:
    Linea::XML::Node* commandNode(Linea::Extension::Extension* module) const;
    std::string
    scriptLocation(Linea::Extension::Extension* module, Linea::XML::Node* command) const;
};

} // namespace Linea::Extension::Implementation

#endif // LINEA_EXTENSION_IMPLEMENTATION_SCRIPT_H
