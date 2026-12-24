// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef LINEA_EXTENSION_INTERNAL_FILTER_FILTER_H
#define LINEA_EXTENSION_INTERNAL_FILTER_FILTER_H

/*
 * Copyright (C) 2008 Authors:
 *   Ted Gould <ted@gould.cx>
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include <glibmm/i18n.h>

#include "extension/implementation/implementation.h"

namespace Linea {

namespace XML {
struct Document;
}

namespace Extension {

class Effect;
class Extension;
class ExecutionEnv;

namespace Internal {
namespace Filter {

class Filter : public Linea::Extension::Implementation::Implementation {
protected:
    const gchar* _filter; // TODO: fix leaking filter strings.
    virtual const gchar* get_filter_text(Linea::Extension::Extension* ext);

private:
    Linea::XML::Document* get_filter(Linea::Extension::Extension* ext);
    bool apply_filter(Linea::Extension::Effect* module, SPItem* item) override;

public:
    Filter();
    Filter(const gchar* filter);
    ~Filter() override;

    bool load(Linea::Extension::Extension* module) override;
    Linea::Extension::Implementation::ImplementationDocumentCache* newDocCache(Linea::Extension::Extension* ext,
                                                                                  SPDesktop* desktop) override;
    void effect(Linea::Extension::Effect* module, ExecutionEnv* executionEnv, SPDesktop* desktop,
                Linea::Extension::Implementation::ImplementationDocumentCache* docCache) override;

    static void filter_init(const gchar* id, const gchar* name, const gchar* submenu, const gchar* tip,
                            const gchar* filter);
    static void filters_all();

    /* File loader related */
    static void filters_all_files();
    static void filters_load_node(Linea::XML::Node* node, gchar* menuname);
};

}; /* namespace Filter */
}; /* namespace Internal */
}; /* namespace Extension */
}; /* namespace Linea */

#endif // LINEA_EXTENSION_INTERNAL_FILTER_FILTER_H
