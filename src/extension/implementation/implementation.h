// SPDX-License-Identifier: GPL-2.0-or-later
/*
    Author:  Ted Gould <ted@gould.cx>
    Copyright (c) 2003-2005,2007

    Released under GNU GPL v2+, read the file 'COPYING' for more information.

    This file is the backend to the extensions system.  These are
    the parts of the system that most users will never see, but are
    important for implementing the extensions themselves.  This file
    contains the base class for all of that.
*/
#ifndef SEEN_LINEA_EXTENSION_IMPLEMENTATION_H
#define SEEN_LINEA_EXTENSION_IMPLEMENTATION_H

#include <memory>
#include <vector>
#include <glibmm/value.h>
#include <sigc++/signal.h>
#include <2geom/forward.h>

#include "extension/output.h"

class QWidget;

class SPDesktop;
class SPDocument;
class SPPage;
class SPStyle;
class SPItem;

namespace Linea {

namespace XML {
class Node;
}

namespace Extension {

class Effect;
class Extension;
class Template;
class TemplatePreset;
class Input;
class Output;
class Print;
class ExecutionEnv;

typedef std::vector<std::shared_ptr<TemplatePreset>> TemplatePresets;

namespace Implementation {

/**
 * A cache for the document and this implementation.
 */
class ImplementationDocumentCache {
    /**
     * The document that this instance is working on.
     */
    SPDesktop* _desktop;

public:
    explicit ImplementationDocumentCache(SPDesktop* desktop) { _desktop = desktop; };

    virtual ~ImplementationDocumentCache() { return; };
    const SPDesktop* desktop() { return _desktop; }
};

/**
 * Base class for all implementations of modules.  This is whether they are done systematically by
 * having something like the scripting system, or they are implemented internally they all derive
 * from this class.
 */
class Implementation {
public:
    // ----- Constructor / destructor -----
    Implementation() = default;

    virtual ~Implementation() = default;

    // ----- Basic functions for all Extension -----
    virtual bool load(Linea::Extension::Extension* /*module*/) { return true; }

    virtual void unload(Linea::Extension::Extension* /*module*/) {}

    /**
     * Create a new document cache object.
     * This function just returns \c NULL.  Subclasses are likely
     * to reimplement it to do something useful.
     * @param  ext  The extension that is referencing us
     * @param  doc  The document to create the cache of
     * @return A new document cache that is valid as long as the document
     *         is not changed.
     */
    virtual ImplementationDocumentCache* newDocCache(Linea::Extension::Extension* /*ext*/, SPDesktop* /*desktop*/) {
        return nullptr;
    }

    /** Verify any dependencies. */
    virtual bool check(Linea::Extension::Extension* /*module*/) { return true; }

    virtual bool cancelProcessing() { return true; }
    virtual void commitDocument() {}

    // Indicate if the implementation has it's own GUI replacing prefs
    virtual bool custom_gui() const { return false; }

    // ---- Template and Page functions -----
    virtual std::unique_ptr<SPDocument> new_from_template(Linea::Extension::Template*);
    virtual void get_template_presets(const Template* tmod, TemplatePresets& presets) const {};
    virtual void resize_to_template(Linea::Extension::Template* tmod, SPDocument* doc, SPPage* page) {};
    virtual bool match_template_size(Linea::Extension::Template* tmod, double width, double height) { return false; }

    // ----- Input functions -----
    /**
     * Open a file.
     * @param filename File path. Value is in platform-native encoding (see Glib::filename_to_utf8).
     */
    virtual std::unique_ptr<SPDocument> open(Linea::Extension::Input* module, const char* filename,
                                             bool is_importing);

    // ----- Output functions -----
    /** Find out information about the file. */
    virtual void save(Linea::Extension::Output* /*module*/, SPDocument* /*doc*/, const gchar* /*filename*/) {
        throw Linea::Extension::Output::save_failed(); // flag the lack of implementation to the user
    }
    /**
     * Convert from PNG to raster format.
     *
     * The function takes a PNG file and converts it into the specific format.
     *
     * @param png_file Path to input file in PNG format.
     *             Value is in platform-native encoding (see Glib::filename_to_utf8).
     * @param filename Path to output file.
     *             Value is in platform-native encoding (see Glib::filename_to_utf8).
     */
    virtual void export_raster(Linea::Extension::Output* module, const SPDocument* doc, const std::string& png_file,
                               const gchar* filename) {}

    // ----- Effect functions -----
    /** Find out information about the file. */
    virtual QWidget* prefs_effect(Linea::Extension::Effect* module, SPDesktop* desktop,
                                  sigc::signal<void()>* changeSignal, ImplementationDocumentCache* docCache);
    virtual void effect(Linea::Extension::Effect* /*module*/, ExecutionEnv* /*executionEnv*/, SPDesktop* /*desktop*/,
                        ImplementationDocumentCache* /*docCache*/);
    virtual void effect(Linea::Extension::Effect* /*module*/, ExecutionEnv* /*executionEnv*/, SPDocument* document) {
    }

    virtual bool apply_filter(Linea::Extension::Effect* module, SPItem* item) { return false; }

    // ----- Print functions -----
    virtual unsigned setup(Linea::Extension::Print* /*module*/) { return 0; }
    virtual unsigned set_preview(Linea::Extension::Print* /*module*/) { return 0; }

    virtual unsigned begin(Linea::Extension::Print* /*module*/, SPDocument* /*doc*/) { return 0; }
    virtual unsigned finish(Linea::Extension::Print* /*module*/) { return 0; }

    /**
     * Tell the printing engine whether text should be text or path.
     * Default value is false because most printing engines will support
     * paths more than they'll support text.  (at least they do today)
     * \retval true  Render the text as a path
     * \retval false Render text using the text function (above)
     */
    virtual bool textToPath(Linea::Extension::Print* /*ext*/) { return false; }

    /**
     * Get "fontEmbedded" param, i.e. tell the printing engine whether fonts should be embedded.
     * Only available for Adobe Type 1 fonts in EPS output as of now
     * \retval true Fonts have to be embedded in the output so that the user might not need
     *              to install fonts to have the interpreter read the document correctly
     * \retval false Do not embed fonts
     */
    virtual bool fontEmbedded(Linea::Extension::Print* /*ext*/) { return false; }

    // ----- Rendering methods -----
    virtual unsigned bind(Linea::Extension::Print* /*module*/, const Geom::Affine& /*transform*/,
                          float /*opacity*/) {
        return 0;
    }
    virtual unsigned release(Linea::Extension::Print* /*module*/) { return 0; }
    virtual unsigned fill(Linea::Extension::Print* /*module*/, const Geom::PathVector& /*pathv*/,
                          const Geom::Affine& /*ctm*/, const SPStyle* /*style*/, const Geom::OptRect& /*pbox*/,
                          const Geom::OptRect& /*dbox*/, const Geom::OptRect& /*bbox*/) {
        return 0;
    }
    virtual unsigned stroke(Linea::Extension::Print* /*module*/, const Geom::PathVector& /*pathv*/,
                            const Geom::Affine& /*transform*/, const SPStyle* /*style*/, const Geom::OptRect& /*pbox*/,
                            const Geom::OptRect& /*dbox*/, const Geom::OptRect& /*bbox*/) {
        return 0;
    }
    virtual unsigned image(Linea::Extension::Print* /*module*/, unsigned char* /*px*/, unsigned int /*w*/,
                           unsigned int /*h*/, unsigned int /*rs*/, const Geom::Affine& /*transform*/,
                           const SPStyle* /*style*/) {
        return 0;
    }
    virtual unsigned text(Linea::Extension::Print* /*module*/, const char* /*text*/, const Geom::Point& /*p*/,
                          const SPStyle* /*style*/) {
        return 0;
    }
    virtual void processPath(Linea::XML::Node* /*node*/) {}

    /**
     * If detach = true, when saving to a file, don't store URIs relative to the filename
     */
    virtual void setDetachBase(bool detach) {}
};

} // namespace Implementation
} // namespace Extension
} // namespace Linea

#endif // SEEN_LINEA_EXTENSION_IMPLEMENTATION_H
