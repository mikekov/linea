// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * Expander — collapsible section header button.
 */

#include "expander.h"

#include <QEvent>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QToolButton>

#include "widget-utils.h"

namespace Linea::UI {

Expander::Expander(QWidget* parent)
    : QWidget(parent) {
    _button = new QToolButton(this);
    _button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    _button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    _button->setIconSize(QSize(10, 16));
    setFocusProxy(_button);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    auto layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(_button);

    connect(_button, &QToolButton::clicked, this, [this] {
        if (_expandable) {
            setState(_state == Collapsed ? Expanded : Collapsed);
        }
        Q_EMIT clicked();
    });

    updateIcon();

    setMaximumHeight(defaultButtonSize.height());
}

Expander::Expander(const QString& label, QWidget* parent)
    : Expander(parent) {
    setLabel(label);
}

QString Expander::label() const {
    return _label;
}

void Expander::setLabel(const QString& label) {
    _label = label;
    _button->setText(_icon.isNull() ? label : QString());
    if (_textLabel) {
        _textLabel->setFullText(label);
    }
}

void Expander::setIcon(const QIcon& icon) {
    _icon = icon;
    syncIconContent();
}

void Expander::setState(State state) {
    if (_state == state) return;

    _state = state;
    updateIcon();
    Q_EMIT stateChanged(_state);
}

void Expander::setExpanded(bool expanded) {
    if (!_expandable) return;

    setState(expanded ? Expanded : Collapsed);
}

void Expander::setExpandable(bool expandable) {
    _expandable = expandable;
    updateIcon();
}

void Expander::changeEvent(QEvent* event) {
    if (event->type() == QEvent::EnabledChange) {
        updateIcon();
        syncIconContent();
    }
    QWidget::changeEvent(event);
}

void Expander::updateIcon() {
    _button->setIcon(QIcon(
        !isEnabled() || !_expandable ? ":/icons/undetermined"
        : _state == Expanded         ? ":/icons/expanded"
                                     : ":/icons/collapsed"));
}

void Expander::syncIconContent() {
    const bool hasIcon = !_icon.isNull();

    if (hasIcon && !_contentLayout) {
        // the layout lives inside the button: [arrow][icon][label] renders as
        // one clickable unit; children are transparent so clicks hit _button
        _contentLayout = new QHBoxLayout(_button);
        _contentLayout->setSpacing(4);
        _contentLayout->setContentsMargins(_button->iconSize().width() + 9, 0, 0, 0);
        _iconLabel = new IconWidget(_button);
        _iconLabel->setIcon(_icon);
        _textLabel = new ElidingLabel(_button);
        _textLabel->setOverflowMode(ElidingLabel::OverflowMode::Fade);
        _textLabel->setFont(_button->font());
        _textLabel->setFullText(_label);
        _iconLabel->setAttribute(Qt::WA_TransparentForMouseEvents);
        _textLabel->setAttribute(Qt::WA_TransparentForMouseEvents);
        _textLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        _contentLayout->addWidget(_iconLabel);
        _contentLayout->addWidget(_textLabel, 1);
    } else if (!hasIcon && _contentLayout) {
        delete _iconLabel;
        delete _textLabel;
        delete _contentLayout;
        _iconLabel = nullptr;
        _textLabel = nullptr;
        _contentLayout = nullptr;
    }

    _button->setText(hasIcon ? QString() : _label);
    if (hasIcon) {
        _iconLabel->setIcon(_icon);
    }
}

} // namespace Linea::UI
