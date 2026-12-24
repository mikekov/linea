// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Authors:
 *   Ted Gould <ted@gould.cx>
 *
 * Copyright (C) 2005 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "extension/implementation/implementation.h"

namespace Linea {
namespace Extension {

class Effect;
class Extension;

namespace Internal {

/** \brief  Implementation class of the GIMP gradient plugin.  This mostly
            just creates a namespace for the GIMP gradient plugin today.
*/
class BlurEdge : public Linea::Extension::Implementation::Implementation {
public:
    bool load(Linea::Extension::Extension* module) override;
    void effect(Linea::Extension::Effect* module, ExecutionEnv* executionEnv, SPDesktop* desktop,
                Linea::Extension::Implementation::ImplementationDocumentCache* docCache) override;
    QWidget* prefs_effect(Linea::Extension::Effect* module, SPDesktop* desktop, sigc::signal<void()>* changeSignal,
                          Linea::Extension::Implementation::ImplementationDocumentCache* docCache) override;

    static void init();
};

}; /* namespace Internal */
}; /* namespace Extension */
}; /* namespace Linea */
