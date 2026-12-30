#ifndef LINEA_ACTION_REGISTRY_H
#define LINEA_ACTION_REGISTRY_H

#include <QAction>
#include <QActionGroup>
#include <QObject>
#include <QStringList>
#include <array>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

#include "action-meta.h"
#include "linea-application.h"
#include "linea-window.h"
#include "ui/shortcut-manager.h"

class QAction;
class LineaWindow;

// Forward declarations
enum class ActionScope;
struct ActionGroup;

// Action registry for UI discovery
class ActionRegistry : public QObject {
    Q_OBJECT
public:
    static ActionRegistry& get();

    void registerGroup(const ActionGroup& group);
    std::vector<const ActionGroup*> allGroups() const;
    const ActionGroup* findGroup(const char* id) const;

    // Register all actions defined by a span of ActionSpec<Context>
    template <typename Context>
    void registerActions(LineaApplication* app, std::span<const ActionSpec<Context>> entries, bool radioGroup = false);

    // Register all actions defined by a fixed-size array of ActionSpec<Context>
    template <typename Context, std::size_t N>
    void registerActions(LineaApplication* app, const std::array<ActionSpec<Context>, N>& entries,
                         bool radioGroup = false);

    // Create and register actions (templates avoid std::function overhead)
    template <typename Context, typename Callback>
    QAction* createAction(const ActionSpec<Context>& meta, Callback callback);

    template <typename Context, typename Callback, typename StateQuery>
    QAction* createBoolAction(const ActionSpec<Context>& meta, Callback callback, StateQuery state_query,
                              bool initial = false);

    // Apply dual-label swapping to a bool action (called by createBoolAction).
    void setupDualLabel(QAction* action, const char* checked_label);
    // Apply dual-icon swapping to a bool action (called by createBoolAction).
    void setupDualIcon(QAction* action, const char* checked_icon);

    // Sync all stateful actions (those with state query callbacks).
    // Updates checked states via setChecked — fires toggled (so buttons
    // update) but NOT triggered (so callbacks with side effects don't run).
    void syncAllActions();

    // Sync one action by id — same as syncAllActions but for callers that
    // know exactly which action's backing state changed.
    void syncAction(const std::string& id);

    // get action ID; throws if not found
    QAction* action(const std::string& id) const;

    bool hasAction(const std::string& id) const;

    // ids of all registered actions, sorted — for discovery and completion
    std::vector<std::string> actionIds() const;

    ActionRegistry(const ActionRegistry&) = delete;
    ActionRegistry& operator = (const ActionRegistry&) = delete;

private:
    ActionRegistry();
    ~ActionRegistry() = default;

    void registerAction(const std::string& id, QAction* action);
    QAction* createActionBase(const char* id, const char* label, const char* icon_name, const char* tooltip);

    std::vector<const ActionGroup*> _groups;
    std::unordered_map<std::string, QAction*> _actionMap;
    std::unordered_map<QAction*, std::function<bool()>> _stateQueries;
    std::unordered_map<QAction*, std::function<bool()>> _enabledQueries;
};

template <typename Context, typename Callback>
QAction* ActionRegistry::createAction(const ActionSpec<Context>& meta, Callback callback) {
    auto action = createActionBase(meta.id, meta.label, meta.icon_name, meta.tooltip);
    if (!meta.section.empty()) {
        action->setProperty("section", QString::fromStdString(meta.section.raw()));
    }
    if (meta.full_label) {
        action->setProperty("full_label", QString::fromUtf8(meta.full_label));
    }
    QObject::connect(action, &QAction::triggered, this, [callback]() { callback(); });
    registerAction(meta.id, action);
    return action;
}

template <typename Context, typename Callback, typename StateQuery>
QAction* ActionRegistry::createBoolAction(const ActionSpec<Context>& meta, Callback callback, StateQuery state_query,
                                          bool initial) {
    auto action = createActionBase(meta.id, meta.label, meta.icon_name, meta.tooltip);
    if (!meta.section.empty()) {
        action->setProperty("section", QString::fromStdString(meta.section.raw()));
    }
    if (meta.full_label) {
        action->setProperty("full_label", QString::fromUtf8(meta.full_label));
    }
    action->setCheckable(true);
    action->setChecked(initial);
    // NOTE:
    // Side-effect callback on triggered (user activation only), NOT toggled.
    // setChecked from syncAllActions fires toggled (buttons update) but not
    // triggered (no side-effect re-entry). After the callback runs, re-query
    // this action's own state and correct its checked state if the callback
    // didn't actually change the underlying state. Mutually-exclusive groups
    // are handled by QActionGroup (Qt unchecks the others automatically).
    QObject::connect(action, &QAction::triggered, this, [this, action, callback, state_query](bool checked) {
        callback(checked);
        action->setChecked(state_query());
        // Sibling actions in an exclusive QActionGroup observe the same underlying state
        // but Qt only unchecks them — re-query each to restore the right mark.
        if (auto group = action->actionGroup()) {
            for (auto sibling : group->actions()) {
                if (sibling == action) continue;
                if (auto it = _stateQueries.find(sibling); it != _stateQueries.end()) {
                    sibling->setChecked(it->second());
                }
            }
        }
    });
    if (meta.checked_label) {
        setupDualLabel(action, meta.checked_label);
    }
    if (meta.checked_icon) {
        setupDualIcon(action, meta.checked_icon);
    }
    registerAction(meta.id, action);
    _stateQueries[action] = state_query;
    return action;
}

namespace details {

template <typename>
inline constexpr bool dependent_false_v = false;

template <typename Context>
Context active_context(LineaApplication* app) {
    if constexpr (std::same_as<Context, LineaApplication*>) {
        return app;
    } else if constexpr (std::same_as<Context, LineaWindow*>) {
        return app->get_active_window();
    } else if constexpr (std::same_as<Context, SPDocument*>) {
        return app->get_active_document();
    } else if constexpr (std::same_as<Context, Linea::Selection*>) {
        return app->get_active_selection();
    } else if constexpr (std::same_as<Context, SPDesktop*>) {
        return app->get_active_desktop();
    } else {
        static_assert(dependent_false_v<Context>, "Unsupported action context");
        return {};
    }
}

} // namespace details

template <typename Context>
void ActionRegistry::registerActions(LineaApplication* app, std::span<const ActionSpec<Context>> entries,
                                     bool radioGroup) {
    assert(app);
    if (!app) return;

    auto wnd = app->get_active_window();
    assert(wnd);
    if (!wnd) return;

    auto group = radioGroup ? new QActionGroup(wnd) : nullptr;

    for (const auto& entry : entries) {
        auto enabled_query = [app, enabled = entry.enabled]() {
            auto context = details::active_context<Context>(app);
            // Application and window contexts always resolve once a window exists.
            // Document-bound scopes (desktop, document, selection) cannot run their
            // callback without a context, so they report disabled rather than
            // enabled-but-inert.
            if constexpr (!std::same_as<Context, LineaApplication*> &&
                          !std::same_as<Context, LineaWindow*>) {
                if (!context) {
                    return false;
                }
            }
            if (!enabled) {
                return true;
            }
            return context && enabled(context);
        };

        if (entry.state) {
            auto state_query = [app, state = entry.state]() {
                if (auto context = details::active_context<Context>(app)) {
                    return state(context);
                }
                return false;
            };
            auto initial = state_query();
            auto action = createBoolAction(
                entry,

                [app, fn = entry.callback](bool) {
                    auto context = details::active_context<Context>(app);
                    if (context && fn) {
                        fn(context);
                    }
                },

                state_query, initial);

            action->setEnabled(enabled_query());
            _enabledQueries[action] = enabled_query;
            wnd->addAction(action);
            if (group) group->addAction(action);
        } else {
            auto action = createAction(entry, [app, fn = entry.callback]() {
                auto context = details::active_context<Context>(app);
                if (context && fn) {
                    fn(context);
                }
            });

            action->setEnabled(enabled_query());
            _enabledQueries[action] = enabled_query;
            wnd->addAction(action);
            if (group) group->addAction(action);
        }
    }
}

template <typename Context, std::size_t N>
void ActionRegistry::registerActions(LineaApplication* app, const std::array<ActionSpec<Context>, N>& entries,
                                     bool radioGroup) {
    registerActions<Context>(app, std::span<const ActionSpec<Context>>(entries), radioGroup);
}

#endif
