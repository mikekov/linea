// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Linea::SelectionDescriber - shows messages describing selection
 *
 * Authors:
 *   MenTaLguY <mental@rydia.net>
 *
 * Copyright (C) 2004 MenTaLguY
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef LINEA_SELECTION_DESCRIBER_H
#define LINEA_SELECTION_DESCRIBER_H

#include <sigc++/scoped_connection.h>

#include "message-context.h"

namespace Linea {

class MessageStack;
class Selection;

class SelectionDescriber : public sigc::trackable {
public:
    SelectionDescriber(Linea::Selection* selection, MessageStack& stack, char* when_selected, char* when_nothing);
    ~SelectionDescriber();

    void updateMessage(Linea::Selection* selection);

private:
    sigc::scoped_connection _selection_changed_connection;

    MessageContext _context;

    char* _when_selected;
    char* _when_nothing;
};

} // namespace Linea

#endif // LINEA_SELECTION_DESCRIBER_H
