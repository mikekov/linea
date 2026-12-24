// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef LINEA_EXTENSION_INTERNAL_BITMAP_IMAGEMAGICK_H
#define LINEA_EXTENSION_INTERNAL_BITMAP_IMAGEMAGICK_H

/*
 * Copyright (C) 2007 Authors:
 *   Christopher Brown <audiere@gmail.com>
 *   Ted Gould <ted@gould.cx>
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "extension/implementation/implementation.h"

class SPItem;

namespace Magick {
class Image;
}

namespace Linea {
namespace Extension {

class Effect;
class Extension;

namespace Internal {
namespace Bitmap {

class ImageMagick : public Linea::Extension::Implementation::Implementation {
public:
    /* Functions to be implemented by subclasses */
    virtual void applyEffect(Magick::Image* /*image*/) {};
    virtual void refreshParameters(Linea::Extension::Effect* /*module*/) {};
    virtual void postEffect(Magick::Image* /*image*/, SPItem* /*item*/) {};

    /* Functions implemented from ::Implementation */
    bool load(Linea::Extension::Extension* module) override;
    Linea::Extension::Implementation::ImplementationDocumentCache* newDocCache(Linea::Extension::Extension* ext,
                                                                                  SPDesktop* desktop) override;
    void effect(Linea::Extension::Effect* module, ExecutionEnv* executionEnv, SPDesktop* desktop,
                Linea::Extension::Implementation::ImplementationDocumentCache* docCache) override;
    QWidget* prefs_effect(Linea::Extension::Effect* module, SPDesktop* desktop, sigc::signal<void()>* changeSignal,
                          Linea::Extension::Implementation::ImplementationDocumentCache* docCache) override;
};

}; /* namespace Bitmap */
}; /* namespace Internal */
}; /* namespace Extension */
}; /* namespace Linea */

#endif // LINEA_EXTENSION_INTERNAL_BITMAP_IMAGEMAGICK_H
