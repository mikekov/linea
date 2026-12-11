// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * MessageContext - context for posting status messages
 *
 * Authors:
 *   MenTaLguY <mental@rydia.net>
 *
 * Copyright (C) 2004 MenTaLguY
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "message-context.h"

#include <glib.h>

#include "message-stack.h"

namespace Inkscape {

MessageContext::MessageContext(MessageStack& stack)
    : _stack{&stack} {}

MessageContext::~MessageContext() {
    clear();
}

void MessageContext::set(MessageType type, const gchar* message) {
    if (_message_id) {
        _stack->cancel(_message_id);
    }
    _message_id = _stack->push(type, message);
}

void MessageContext::setF(MessageType type, const gchar* format, ...) {
    va_list args;
    va_start(args, format);
    setVF(type, format, args);
    va_end(args);
}

void MessageContext::setVF(MessageType type, const gchar* format, va_list args) {
    gchar* message = g_strdup_vprintf(format, args);
    set(type, message);
    g_free(message);
}

void MessageContext::flash(MessageType type, const gchar* message) {
    if (_flash_message_id) {
        _stack->cancel(_flash_message_id);
    }
    _flash_message_id = _stack->flash(type, message);
}

void MessageContext::flashF(MessageType type, const gchar* format, ...) {
    va_list args;
    va_start(args, format);
    flashVF(type, format, args);
    va_end(args);
}

void MessageContext::flashVF(MessageType type, const gchar* format, va_list args) {
    gchar* message = g_strdup_vprintf(format, args);
    flash(type, message);
    g_free(message);
}

void MessageContext::clear() {
    if (_message_id) {
        _stack->cancel(_message_id);
        _message_id = 0;
    }
    if (_flash_message_id) {
        _stack->cancel(_flash_message_id);
        _flash_message_id = 0;
    }
}

} // namespace Inkscape
