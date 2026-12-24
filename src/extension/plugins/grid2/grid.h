// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Authors:
 *   Ted Gould <ted@gould.cx>
 *
 * Copyright (C) 2004-2005 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef SEEN_PLUGINS_GRID_H
#define SEEN_PLUGINS_GRID_H

#include <glib.h>
#include <gmodule.h>

#include "extension/implementation/implementation.h"
#include "inkscape-version.cpp"

namespace Linea {
namespace Extension {

class Effect;
class Extension;

namespace Internal {

/** \brief  Implementation class of the GIMP gradient plugin.  This mostly
            just creates a namespace for the GIMP gradient plugin today.
*/
class Grid : public Linea::Extension::Implementation::Implementation {
public:
    bool load(Linea::Extension::Extension* module) override;
    void effect(Linea::Extension::Effect* module, ExecutionEnv*, SPDesktop* desktop,
                Linea::Extension::Implementation::ImplementationDocumentCache* docCache) override;
    QWidget* prefs_effect(Linea::Extension::Effect* module, SPDesktop* desktop, sigc::signal<void()>* changeSignal,
                          Linea::Extension::Implementation::ImplementationDocumentCache* docCache) override;
};

}; /* namespace Internal */
}; /* namespace Extension */
}; /* namespace Linea */

extern "C" G_MODULE_EXPORT Linea::Extension::Implementation::Implementation* GetImplementation() {
    return new Linea::Extension::Internal::Grid();
}
extern "C" G_MODULE_EXPORT const gchar* GetInkscapeVersion() {
    return Inkscape::version_string;
}
#endif
