#include "action-registry.h"

#include <QAction>
#include <QActionGroup>
#include <QIcon>
#include <cstring>
#include <iostream>
#include <stdexcept>

#include "action-meta.h"
#include "linea-window.h"
#include "ui/shortcut-manager.h"

ActionRegistry::ActionRegistry() {
    // Re-apply user-edited shortcuts to live QActions when they change.
    ShortcutManager::instance().shortcutChanged.connect([this](const QString& id, const QKeySequence&) {
        auto& manager = ShortcutManager::instance();
        if (id.isEmpty()) {
            for (const auto& [actionId, action] : _actionMap) {
                manager.applyTo(action, QString::fromStdString(actionId));
            }
        } else if (auto it = _actionMap.find(id.toStdString()); it != _actionMap.end()) {
            manager.applyTo(it->second, id);
        }
    });
}

ActionRegistry& ActionRegistry::get() {
    static ActionRegistry instance;
    return instance;
}

void ActionRegistry::registerGroup(const ActionGroup& group) {
    _groups.push_back(&group);
}

void ActionRegistry::registerAction(const std::string& id, QAction* action) {
    auto it = _actionMap.find(id);
    if (it != _actionMap.end()) {
        // Action already exists
        throw std::runtime_error("Action already exists: " + id);
    }
    _actionMap[id] = action;
}

QAction*
ActionRegistry::createActionBase(const char* id, const char* label, const char* icon_name, const char* tooltip) {
    auto action = new QAction(label, this);
    action->setObjectName(id);
    if (icon_name) {
        action->setIcon(QIcon(":/icons/" + QString::fromUtf8(icon_name)));
    }
    if (tooltip) {
        action->setToolTip(tooltip);
    }
    ShortcutManager::instance().applyTo(action, QString::fromUtf8(id));
    return action;
}

std::vector<const ActionGroup*> ActionRegistry::allGroups() const {
    return _groups;
}

const ActionGroup* ActionRegistry::findGroup(const char* id) const {
    for (const auto group : _groups) {
        if (group->id && strcmp(group->id, id) == 0) {
            return group;
        }
    }
    return nullptr;
}

QAction* ActionRegistry::action(const std::string& id) const {
    auto it = _actionMap.find(id);
    if (it == _actionMap.end()) {
        std::cerr << "Action not found: " << id << std::endl;
        throw std::runtime_error("Action not found: " + id);
    }
    return it->second;
}

bool ActionRegistry::hasAction(const std::string& id) const {
    return _actionMap.find(id) != _actionMap.end();
}

std::vector<std::string> ActionRegistry::actionIds() const {
    std::vector<std::string> ids;
    ids.reserve(_actionMap.size());
    for (const auto& [id, action] : _actionMap) {
        ids.push_back(id);
    }
    std::sort(ids.begin(), ids.end());
    return ids;
}

void ActionRegistry::syncAllActions() {
    for (auto& [action, state_query] : _stateQueries) {
        if (action->isCheckable()) {
            action->setChecked(state_query());
        }
    }

    for (auto& [action, enabled_query] : _enabledQueries) {
        action->setEnabled(enabled_query());
    }
}

void ActionRegistry::syncAction(const std::string& id) {
    auto it = _actionMap.find(id);
    if (it == _actionMap.end()) {
        std::cerr << "ActionRegistry::syncAction: Action not found: " << id << std::endl;
        return;
    }
    auto action = it->second;

    if (auto q = _stateQueries.find(action); q != _stateQueries.end() && action->isCheckable()) {
        action->setChecked(q->second());
    }
    if (auto q = _enabledQueries.find(action); q != _enabledQueries.end()) {
        action->setEnabled(q->second());
    }
}

void ActionRegistry::setupDualLabel(QAction* action, const char* checked_label) {
    auto unchecked_text = action->text();
    auto checked_text = QString::fromUtf8(checked_label);
    QObject::connect(action, &QAction::toggled, action, [action, unchecked_text, checked_text](bool on) {
        action->setText(on ? checked_text : unchecked_text);
    });
    action->setText(action->isChecked() ? checked_text : unchecked_text);
}

void ActionRegistry::setupDualIcon(QAction* action, const char* checked_icon) {
    action->setProperty("iconToggle", true);
    auto unchecked = action->icon();
    auto checked = QIcon(QString(":/icons/%1").arg(checked_icon));
    QObject::connect(action, &QAction::toggled, action, [action, unchecked, checked](bool on) {
        action->setIcon(on ? checked : unchecked);
    });
    action->setIcon(action->isChecked() ? checked : unchecked);
}
