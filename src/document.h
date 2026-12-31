// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef SEEN_SP_DOCUMENT_H
#define SEEN_SP_DOCUMENT_H

/** \file
 * SPDocument: Typed SVG document implementation
 */
/* Authors:
 *   Lauris Kaplinski <lauris@kaplinski.com>
 *   MenTaLguY <mental@rydia.net>
 *   Jon A. Cruz <jon@joncruz.org>
 *   Abhishek Sharma
 *
 * Copyright (C) 2004-2005 MenTaLguY
 * Copyright (C) 1999-2002 Lauris Kaplinski
 * Copyright (C) 2000-2001 Ximian, Inc.
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include <QTimer>
#include <chrono>
#include <cstddef>  // for size_t
#include <deque>    // for deque
#include <map>      // for map
#include <memory>   // for unique_ptr, default_de...
#include <optional>
#include <queue>    // for queue
#include <span>
#include <string> // for string
#include <string_view>
#include <unordered_map>                    // for unordered_map
#include <vector>                           // for vector
#include <boost/ptr_container/ptr_list.hpp> // for ptr_list
#include <giomm/simpleactiongroup.h>        // for SimpleActionGroup
#include <glib.h>                           // for GQuark, gboolean, gchar
#include <glibmm/refptr.h>                  // for RefPtr
#include <glibmm/ustring.h>                 // for ustring
#include <sigc++/connection.h>              // for connection
#include <sigc++/signal.h>                  // for signal
#include <2geom/affine.h>                   // for Affine
#include <2geom/rect.h>                     // for Rect, OptRect
#include <2geom/transforms.h>               // for Scale

#include "3rdparty/libcroco/src/cr-cascade.h" // for CRCascade
#include "composite-undo-stack-observer.h"
#include "swatch-type.h"

// This variable is introduced with 0.92.1
// with the introduction of automatic fix
// for files detected to have been created
// with previous versions to have a similar
// look in 0.92+.
extern bool sp_no_convert_text_baseline_spacing;

// This variable is introduced with 0.92.1
// with the introduction of automatic fix
// for files detected to have been created
// with previous versions to have a similar
// look in 0.92+.
extern bool sp_do_not_fix_pre_92;

namespace Avoid {
class Router;
}

namespace Linea {
class RecentColors;
}

namespace Linea::Css {
class DocumentStyleSheet;
}

class Persp3D;
class Persp3DImpl;
class SPDefs;
class SPGroup;
class SPItem;
class SPItemCtx;
class SPNamedView;
class SPObject;
class SPRoot;

namespace Linea {
class DocumentUndo;
class Event;
class EventLog;
class PageManager;
namespace Colors {
class DocumentCMS;
}
class Selection;
class UndoStackObserver;
namespace XML {
struct Document;
class Event;
class Node;
} // namespace XML
namespace Util {
class Unit;
class Quantity;
} // namespace Util
} // namespace Linea

/// Typed SVG document implementation.
class SPDocument {
public:
    /// For sanity check in SPObject::requestDisplayUpdate
    unsigned update_in_progress = 0;

    SPDocument();
    ~SPDocument();
    SPDocument(const SPDocument&) = delete;
    SPDocument& operator = (const SPDocument&) = delete;

    static int get_new_doc_number();

    // Document creation ------------------
    static std::unique_ptr<SPDocument> createDoc(Linea::XML::Document* rdoc, const char* filename, const char* base,
                                                 const char* name, SPDocument* parent = nullptr);
    static std::unique_ptr<SPDocument> createNewDoc(const char* filename, bool make_new = false,
                                                    SPDocument* parent = nullptr);
    static std::unique_ptr<SPDocument> createNewDocFromMem(std::span<const char> buffer,
                                                           const std::string& filename = "");
    SPDocument* createChildDoc(const std::string& filename);

    void setPages(bool enabled);
    void prunePages(const std::string& page_nums, bool invert = false);

    // Make a deep copy.
    std::unique_ptr<SPDocument> copy() const;
    enum class ImportLayersMode {
        None,
        ToGroup, // convert layers to groups
        // Merge //TODO: implement
    };
    enum class ImportRoot {
        None,
        AlwaysGroup,   // always create new group at root
        WhenNeeded,    // Create group if needed for applying properties
        Single,        // Keep single object at root, group when needed
        UngroupSingle, // Single+ungroup when possible
    };
    void import(SPDocument& input_doc, Linea::XML::Node* parent, Linea::XML::Node* after_node,
                Geom::Affine transform, std::vector<Linea::XML::Node*>* pasted_objects_result = nullptr,
                ImportRoot rootMode = ImportRoot::None, ImportLayersMode layerMode = ImportLayersMode::None);
    // Substitute doc root
    void rebase(Linea::XML::Document* new_xmldoc, bool keep_namedview = true);
    // Substitute doc root with a file
    void rebase(const gchar* file, bool keep_namedview = true);
    // Substitute doc root with file in disk
    void rebase(bool keep_namedview = true);
    // Document status --------------------
    void setVirgin(bool Virgin) { virgin = Virgin; }
    bool getVirgin() { return virgin; }

    bool isModifiedSinceSave() const { return modified_since_save; }
    bool isModifiedSinceAutoSave() const { return modified_since_autosave; }
    void setModifiedSinceSave(const bool modified = true);
    void setModifiedSinceAutoSaveFalse() { modified_since_autosave = false; };

    bool idle_handler();
    bool rerouting_handler();

    void requestModified();
    bool _updateDocument(int flags,
                         unsigned int object_modified_tag = 0); // Used by stand-alone sp_document_idle_handler
    int ensureUpToDate(unsigned int object_modified_tag = 0);

    bool addResource(const char* key, SPObject* object);
    bool removeResource(const char* key, SPObject* object);
    const std::vector<SPObject*>& getResourceList(const char* key);
    void process_pending_resource_changes();

    void do_change_filename(const char* const filename, const bool rebase);
    void changeFilenameAndHrefs(const char* filename);
    void setXMLDialogSelectedObject(SPObject* activexmltree) { _activexmltree = activexmltree; }
    SPObject* getXMLDialogSelectedObject() { return _activexmltree; }

    Linea::EventLog* get_event_log() { return _event_log.get(); }

    Linea::PageManager& getPageManager() { return *_page_manager; }
    const Linea::PageManager& getPageManager() const { return *_page_manager; }

    Linea::Colors::DocumentCMS& getDocumentCMS() { return *_cms_manager; }
    const Linea::Colors::DocumentCMS& getDocumentCMS() const { return *_cms_manager; }

private:
    void _importDefsNode(SPDocument* source, Linea::XML::Node* defs, Linea::XML::Node* target_defs);
    SPObject* _activexmltree;

    std::optional<int> _clone_compensation_override;

    std::unique_ptr<Linea::PageManager> _page_manager;
    std::unique_ptr<Linea::Colors::DocumentCMS> _cms_manager;

    std::queue<GQuark> pending_resource_changes;

    SPDocument* _searchForChild(const std::string& filename, const SPDocument* avoid = nullptr);

    // Document swatches --------------------
    // Watches the first <svg:style> element and maintains the document's
    // swatch list — the color-valued custom properties of its ':root' rule,
    // in stylesheet order and keyed by property name ("--name"). Bound in
    // createDoc once the repr root exists.
    std::unique_ptr<Linea::Css::DocumentStyleSheet> _style_sheet;
    Linea::SwatchSet _swatches;
    sigc::signal<void()> _stylesheet_changed_signal;
    void onStyleSheetChanged();

    /** Detect Y-axis orientation change.
     * \return true if change has been detected */
    bool has_yaxis_orientation_changed();
    /** Update desktop transform after Y-axis orientation change.
     * \return shift to apply to display to keep content from scrolling */
    double update_desktop_affine();

public:
    void importDefs(SPDocument* source);

    unsigned int vacuumDocument();

    /******** Getters and Setters **********/

    // Document structure -----------------
    Avoid::Router* getRouter() const { return _router.get(); }

    /** Returns our SPRoot */
    SPRoot* getRoot() { return root; }
    const SPRoot* getRoot() const { return root; }

    /** Return the main defs object for the document. */
    SPDefs* getDefs();

    Linea::XML::Node* getReprRoot() { return rroot; }
    Linea::XML::Node* getReprNamedView();
    SPNamedView* getNamedView();

    /** Our Linea::XML::Document. */
    Linea::XML::Document* getReprDoc() { return rdoc; }
    const Linea::XML::Document* getReprDoc() const { return rdoc; }

    std::vector<Glib::ustring> getLanguages() const;

    SPDocument* getParent() { return _parent_document; }
    const SPDocument* getParent() const { return _parent_document; }

    Linea::Selection* getSelection() { return _selection.get(); }

    /// Clone-compensation mode (SP_CLONE_COMPENSATION_*) forced on uses and
    /// offsets responding to transforms in this document; unset falls back to
    /// the user preference. See TransformOptions::clone_compensation.
    std::optional<int> cloneCompensationOverride() const { return _clone_compensation_override; }
    void setCloneCompensationOverride(std::optional<int> mode) { _clone_compensation_override = mode; }

    // Per-document most-recently-used color list (lazily created; loads
    // persisted entries from the namedview on first access).
    Linea::RecentColors& getRecentColors();

    // Styling
    CRCascade* getStyleCascade() { return style_cascade; }

    // Global CSS custom properties from <style> elements. Shared across the document.
    void updateCssVariables();
    Glib::ustring resolveCssVariableValue(const char* value) const;

    // Document swatches --------------------
    // The document's color swatches in stylesheet order, and the global
    // stylesheet text they live in. Both are maintained live; the signal
    // fires whenever the stylesheet changes.
    const Linea::SwatchSet& swatches() const { return _swatches; }
    const Linea::Swatch* findSwatch(std::string_view name) const;
    bool hasSwatch(std::string_view name) const { return findSwatch(name) != nullptr; }

    std::string styleSheetText() const;
    void setStyleSheetText(const std::string& text);
    sigc::connection connectStyleSheetChanged(sigc::slot<void()>&& slot);

    // File information --------------------

    /** A filename, or NULL */
    void setDocumentFilename(const char* filename);
    const char* getDocumentFilename() const { return document_filename; }

    /** To be used for resolving relative hrefs. */
    void setDocumentBase(const char* document_base);
    const char* getDocumentBase() const { return document_base; };

    /** basename or other human-readable label for the document. */
    const char* getDocumentName() const { return document_name; }

    // Document geometry ------------------------
    const Linea::Util::Unit* getDisplayUnit();

    void setDocumentScale(const double scaleX, const double scaleY);
    void setDocumentScale(const double scale);
    Geom::Scale getDocumentScale(bool computed = true) const;
    void scaleContentBy(const Geom::Scale& delta);

    void setWidthAndHeight(const Linea::Util::Quantity& width, const Linea::Util::Quantity& height,
                           bool changeSize = true);
    Geom::Point getDimensions() const;

    void setWidth(const Linea::Util::Quantity& width, bool changeSize = true);
    void setHeight(const Linea::Util::Quantity& height, bool changeSize = true);
    Linea::Util::Quantity getWidth() const;
    Linea::Util::Quantity getHeight() const;

    void setViewBox();
    void setViewBox(const Geom::Rect& viewBox);
    Geom::Rect getViewBox() const;

    Geom::OptRect preferredBounds() const;
    Geom::OptRect pageBounds();
    void fitToRect(const Geom::Rect& rect, bool with_margins = false);
    void setupViewport(SPItemCtx* ctx);

    // Desktop geometry ------------------------
    /// Document to desktop coordinate transformation.
    const Geom::Affine& doc2dt() const;
    /// Desktop to document coordinate transformation.
    const Geom::Affine& dt2doc() const {
        // Note: doc2dt().inverse() happens to be identical to doc2dt()
        return doc2dt();
    }
    /// True if the desktop Y-axis points down, false if it points up.
    bool yaxisdown() const { return yaxisdir() > 0; }
    /// "1" if the desktop Y-axis points down, "-1" if it points up.
    double yaxisdir() const { return _doc2dt[3]; }
    // return true if coordinate system origin needs to move to current page
    bool get_origin_follows_page();
    void set_origin_follows_page(bool on);
    // signal emitted when Y-axis orientation gets flipped
    sigc::signal<void(double)> get_y_axis_flipped() { return _y_axis_flipped; }

    // Find items -----------------------------
    void bindObjectToId(const char* id, SPObject* object);
    SPObject* getObjectById(const std::string& id) const;
    SPObject* getObjectById(const char* id) const;
    SPObject* getObjectByHref(const std::string& href) const;
    SPObject* getObjectByHref(const char* href) const;

    void bindObjectToRepr(Linea::XML::Node* repr, SPObject* object);
    SPObject* getObjectByRepr(Linea::XML::Node* repr) const;

    std::vector<SPObject*> getObjectsByClass(const Glib::ustring& klass) const;
    std::vector<SPObject*> getObjectsByElement(const Glib::ustring& element, bool custom = false) const;
    std::vector<SPObject*> getObjectsBySelector(const Glib::ustring& selector) const;

    /**
     * @brief Generate a document-wide unique id.
     *
     * Generates an id string not in use by any object in the document.
     * The generated string is based on the given prefix by appending a number.
     */
    std::string generate_unique_id(const char* prefix);

    /**
     * @brief Set the reference document object.
     * Use this function to extend functionality of getObjectById() - it will search in reference document.
     * This is useful when rendering objects that have been copied from this document into a sandbox document.
     * Setting reference will allow sandbox document to find gradients, or linked objects that may have been
     * referenced by copied object.
     * @param document
     */
    void set_reference_document(SPDocument* document);
    SPDocument* get_reference_document();

    /**
     * @brief Object used to temporarily set and then automatically clear reference document.
     */
    struct install_reference_document {
        install_reference_document(SPDocument* inject_into, SPDocument* reference);
        ~install_reference_document();

    private:
        SPDocument* _parent;
    };

    std::vector<SPItem*> getItemsInBox(unsigned int dkey, const Geom::Rect& box, bool take_hidden = false,
                                       bool take_insensitive = false, bool take_groups = true,
                                       bool enter_groups = false, bool enter_layers = true) const;
    std::vector<SPItem*> getItemsPartiallyInBox(unsigned int dkey, const Geom::Rect& box, bool take_hidden = false,
                                                bool take_insensitive = false, bool take_groups = true,
                                                bool enter_groups = false, bool enter_layers = true) const;

    // Box tool -------------------------------
    void setCurrentPersp3D(Persp3D* const persp);
    /*
     * getCurrentPersp3D returns current_persp3d (if non-NULL) or the first
     * perspective in the defs. If no perspective exists, returns NULL.
     */
    Persp3D* getCurrentPersp3D();
    void update_lpobjs();
    void setCurrentPersp3DImpl(Persp3DImpl* const persp_impl) { current_persp3d_impl = persp_impl; }
    Persp3DImpl* getCurrentPersp3DImpl() { return current_persp3d_impl; }

    void getPerspectivesInDefs(std::vector<Persp3D*>& list) const;
    unsigned int numPerspectivesInDefs() const {
        std::vector<Persp3D*> list;
        getPerspectivesInDefs(list);
        return list.size();
    }

    // Document undo/redo ----------------------
    unsigned long serial() const { return _serial; } // Returns document's unique number.
    // Serial of the most recent undo commit; a new undo step bumps it,
    // a coalesced commit keeps it.
    unsigned long undoCommitSerial() const { return _undo_commit_serial; }
    bool isSeeking() const { return seeking; }            // In a transition between two "good" states of document?
    bool isPartial() const { return partial != nullptr; } // In partianl undo/redo transaction
    void resetKey() { actionkey.clear(); }
    const Glib::ustring& action_key() const { return actionkey; }
    bool isSensitive() const { return sensitive; }

    // Garbage collecting ----------------------
    void queueForOrphanCollection(SPObject* object);
    void collectOrphans();

    // Actions ---------------------------------
    // Glib::RefPtr<Gio::SimpleActionGroup> getActionGroup() { return action_group; }

    /************* Data ***************/
private:
    // Document ------------------------------
    std::unique_ptr<Avoid::Router> _router; // Instance of the connector router
    std::unique_ptr<Linea::Selection> _selection;

    // Document status -----------------------

    bool virgin; ///< Has the document never been touched?
    bool modified_since_save = false;
    bool modified_since_autosave = false;
    std::unique_ptr<QTimer> modified_connection;
    bool rerouting_connection_scheduled = false;
    // QObject used as a context/guard for QTimer::singleShot callbacks so they
    // are automatically cancelled when the document is destroyed.
    QObject _qtGuard;

    // Document structure --------------------
    Linea::XML::Document* rdoc; ///< Our Linea::XML::Document
    Linea::XML::Node* rroot;    ///< Root element of Linea::XML::Document

    SPRoot* root; ///< Our SPRoot

    // CSS variables from global <style> elements
    std::unordered_map<std::string, std::string> css_variables;

    // A list of svg documents being used or shown within this document
    std::vector<std::unique_ptr<SPDocument>> _child_documents;
    // Conversely this is a parent document because this is a child.
    SPDocument* _parent_document = nullptr;
    // Reference document to fall back to when getObjectById cannot find element in '*this' document
    SPDocument* _ref_document = nullptr;

    // Styling
    CRCascade* style_cascade;

    // Desktop geometry
    mutable Geom::Affine _doc2dt;

    // File information ----------------------
    char* document_filename; ///< A filename, or NULL
    char* document_base;     ///< To be used for resolving relative hrefs.
    char* document_name;     ///< basename or other human-readable label for the document.

    // Find items ----------------------------
    std::map<std::string, SPObject*> iddef;
    std::map<Linea::XML::Node*, SPObject*> reprdef;

    // Box tool ----------------------------
    Persp3D* current_persp3d; /**< Currently 'active' perspective (to which, e.g., newly created boxes are attached) */
    Persp3DImpl* current_persp3d_impl;

    // Document undo/redo ----------------------
    friend Linea::DocumentUndo;
    std::unique_ptr<Linea::EventLog> _event_log;

    /* Undo/Redo state */
    bool sensitive;                    /* If we save actions to undo stack */
    Linea::XML::Event* partial;     /* partial undo log when interrupted */
    std::deque<Linea::Event*> undo; /* Undo stack of reprs */
    std::deque<Linea::Event*> redo; /* Redo stack of reprs */
    /* Undo listener */
    Linea::CompositeUndoStackObserver undoStackObservers;

    // XXX only for testing!
    std::unique_ptr<Linea::UndoStackObserver> console_output_undo_observer;

    bool seeking;                                        // Related to undo/redo/unique id
    unsigned long _serial;                               // Unique document number (used by undo/redo).
    unsigned long _undo_commit_serial = 0;               // Bumped for each new Event pushed onto `undo`.
    std::unique_ptr<Linea::RecentColors> _recent_colors; // Lazily created recent-colors list.
    Glib::ustring actionkey;                             // Last action key, used to combine actions in undo.
    double action_expires;                               // Expire time for last action key
    std::optional<std::chrono::steady_clock::time_point> undo_timer; // Timer for last action key
    unsigned long object_id_counter; // Steadily-incrementing counter used to assign unique ids to objects.

    // Garbage collecting ----------------------

    std::vector<SPObject*> _collection_queue; ///< Orphans

    // Actions ---------------------------------
    // Glib::RefPtr<Gio::SimpleActionGroup> action_group;

    /*********** Signals **************/

    using IDChangedSignal = sigc::signal<void(SPObject*)>;
    using ResourcesChangedSignal = sigc::signal<void()>;
    using ModifiedSignal = sigc::signal<void(unsigned)>;
    using ObjectBoundSignal = sigc::signal<void()>;
    using FilenameSetSignal = sigc::signal<void(const char*)>;
    using ResizedSignal = sigc::signal<void(double, double)>;
    using ReconstructionStart = sigc::signal<void()>;
    using ReconstructionFinish = sigc::signal<void()>;
    using CommitSignal = sigc::signal<void()>;
    using BeforeCommitSignal = sigc::signal<void()>; // allow to add actions berfore commit to include in undo

    using IDChangedSignalMap = std::map<GQuark, SPDocument::IDChangedSignal>;
    using ResourcesChangedSignalMap = std::map<GQuark, SPDocument::ResourcesChangedSignal>;

    /** Dictionary of signals for id changes */
    IDChangedSignalMap id_changed_signals;

    SPDocument::ModifiedSignal modified_signal;
    SPDocument::ObjectBoundSignal object_bound_signal;
    SPDocument::FilenameSetSignal filename_set_signal;
    SPDocument::ReconstructionStart _reconstruction_start_signal;
    SPDocument::ReconstructionFinish _reconstruction_finish_signal;
    SPDocument::CommitSignal commit_signal;              // Used by friend Linea::DocumentUndo
    SPDocument::BeforeCommitSignal before_commit_signal; // Used by friend Linea::DocumentUndo

    sigc::signal<void()> destroySignal;
    sigc::signal<void()> _saved_or_modified_signal;
    sigc::signal<void(double)> _y_axis_flipped;

public:
    /**
     * @brief Add the observer to the document's undo listener
     * The caller is in charge of freeing any memory allocated to the observer
     * @param observer
     */
    void addUndoObserver(Linea::UndoStackObserver& observer);
    void removeUndoObserver(Linea::UndoStackObserver& observer);

    sigc::connection connectDestroy(sigc::signal<void()>::slot_type slot);
    sigc::connection connectModified(ModifiedSignal::slot_type slot);
    sigc::connection connectObjectBound(ObjectBoundSignal::slot_type slot);
    sigc::connection connectFilenameSet(FilenameSetSignal::slot_type slot);
    sigc::connection connectCommit(CommitSignal::slot_type slot);
    sigc::connection connectBeforeCommit(BeforeCommitSignal::slot_type slot);
    sigc::connection connectIdChanged(const char* id, IDChangedSignal::slot_type slot);
    sigc::connection connectResourcesChanged(const char* key, SPDocument::ResourcesChangedSignal::slot_type slot);
    sigc::connection connectReconstructionStart(ReconstructionStart::slot_type slot, bool first = false);
    sigc::connection connectReconstructionFinish(ReconstructionFinish::slot_type slot);
    sigc::connection connectSavedOrModified(sigc::slot<void()>&& slot);

    /* Resources */
    std::map<std::string, std::vector<SPObject*>> resources;
    ResourcesChangedSignalMap resources_changed_signals; // Used by Extension::Internal::Filter

    void _emitModified(unsigned int object_modified_tag = 0); // Used by SPItem
    void emitReconstructionStart();
    void emitReconstructionFinish();
};

/// RAII scope forcing a clone-compensation mode (SP_CLONE_COMPENSATION_*)
/// for transforms performed on a document; restores the previous override on
/// destruction. Use for operations whose internals cannot take an explicit
/// TransformOptions::clone_compensation.
class CloneCompensationScope {
public:
    CloneCompensationScope(SPDocument* doc, int mode)
        : _doc(doc), _saved(doc->cloneCompensationOverride()) {
        _doc->setCloneCompensationOverride(mode);
    }
    ~CloneCompensationScope() { _doc->setCloneCompensationOverride(_saved); }
    CloneCompensationScope(const CloneCompensationScope&) = delete;
    CloneCompensationScope& operator=(const CloneCompensationScope&) = delete;

private:
    SPDocument* _doc;
    std::optional<int> _saved;
};

/*
 * Ideas: How to overcome style invalidation nightmare
 *
 * 1. There is reference request dictionary, that contains
 * objects (styles) needing certain id. Object::build checks
 * final id against it, and invokes necessary methods
 *
 * 2. Removing referenced object is simply prohibited -
 * needs analyse, how we can deal with situations, where
 * we simply want to ungroup etc. - probably we need
 * Repr::reparent method :( [Or was it ;)]
 *
 */

#endif // SEEN_SP_DOCUMENT_H
