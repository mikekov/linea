#ifndef LINEA_ACTION_META_H
#define LINEA_ACTION_META_H

#include <QString>
#include <glibmm/ustring.h>

// Forward declarations
class LineaWindow;
class SPDocument;
class InkscapeApplication;
class LineaApplication;

namespace Inkscape {
class Selection;
} // namespace Inkscape

enum class ActionScope { Application, Window, Document, Selection };

// Specification for a single action. `Context` is the callback parameter type.
//
// Context = pointer type: `callback`/`state`/`enabled` are invoked by
// ActionRegistry::registerActions against the live context resolved from
// the application at call time.
//
// Context = void (i.e. `ActionSpec<>`, specialized below): callback
// signatures are nullary — for entries wired via
// ActionRegistry::createAction/createBoolAction or needing no context.
template <typename Context = void>
struct ActionSpec {
    // unique action ID
    const char* id;
    // UI label (translated)
    const char* label;
    // section (translated), empty = "Other"
    Glib::ustring section;
    // UI tooltip (translated)
    const char* tooltip;
    // icon name
    const char* icon_name;
    // action's callback (Context-bound tables only)
    void (*callback)(Context) = nullptr;
    // optional state query (for checkable actions)
    bool (*state)(Context) = nullptr;
    // optional checked state label
    const char* checked_label = nullptr;
    // optional enabled state query
    bool (*enabled)(Context) = nullptr;
    // Icon when checked, nullptr for no swap
    const char* checked_icon = nullptr;
    // Standalone label for shortcut browser/palette, nullptr = use `label`
    const char* full_label = nullptr;
};

// void specialization: identical field order, nullary callback signatures
// (void has no parameter type; `void(*)()` is the "no context" case).
template <>
struct ActionSpec<void> {
    const char* id;
    const char* label;
    Glib::ustring section;
    const char* tooltip;
    const char* icon_name;
    void (*callback)() = nullptr;
    bool (*state)() = nullptr;
    const char* checked_label = nullptr;
    bool (*enabled)() = nullptr;
    const char* checked_icon = nullptr;
    const char* full_label = nullptr;
};

// Group info for discovery (used by shortcuts UI)
struct ActionGroup {
    const char* id;      // "tools", "edit", "view"
    const char* section; // N_("Tools"), N_("Edit")
    ActionScope scope;
};

#endif
