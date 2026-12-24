// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Authors:
 *   Ted Gould <ted@gould.cx>
 *
 * Copyright (C) 2006 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef LINEA_EXTENSION_PATHEFFECT_H__
#define LINEA_EXTENSION_PATHEFFECT_H__

#include "extension.h"

class SPDocument;

namespace Linea {
namespace Extension {

class PathEffect : public Extension {
public:
    PathEffect(Linea::XML::Node* in_repr, ImplementationHolder implementation, std::string* base_directory);
    ~PathEffect() override;

    void processPath(SPDocument* doc, Linea::XML::Node* path, Linea::XML::Node* def);
    static void processPathEffects(SPDocument* doc, Linea::XML::Node* path);
}; /* PathEffect */

} // namespace Extension
} // namespace Linea
#endif /* LINEA_EXTENSION_PATHEFFECT_H__ */
