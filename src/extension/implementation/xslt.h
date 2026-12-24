// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Code for handling XSLT extensions
 *
 * Authors:
 *   Ted Gould <ted@gould.cx>
 *
 * Copyright (C) 2006-2007 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef SEEN_LINEA_EXTENSION_IMPEMENTATION_XSLT_H
#define SEEN_LINEA_EXTENSION_IMPEMENTATION_XSLT_H

#include <string>

#include "implementation.h"
#include "libxml/tree.h"
#include "libxslt/xslt.h"
#include "libxslt/xsltInternals.h"

namespace Linea::XML {
class Node;
} // namespace Linea::XML

namespace Linea::Extension::Implementation {

class XSLT : public Implementation {
private:
    std::string _filename;
    xmlDocPtr _parsedDoc = nullptr;
    xsltStylesheetPtr _stylesheet = nullptr;

public:
    XSLT() = default;

    bool load(Linea::Extension::Extension* module) override;
    void unload(Linea::Extension::Extension* module) override;
    void effect(Linea::Extension::Effect* module, ExecutionEnv* env, SPDocument* document) override;

    bool check(Linea::Extension::Extension* module) override;

    std::unique_ptr<SPDocument> open(Linea::Extension::Input* module, const char* filename,
                                     bool is_importing) override;
    void save(Linea::Extension::Output* module, SPDocument* doc, const char* filename) override;
};

} // namespace Linea::Extension::Implementation

#endif // SEEN_LINEA_EXTENSION_IMPEMENTATION_XSLT_H
