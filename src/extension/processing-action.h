// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Authors:
 *   Martin Owens
 *
 * Copyright (C) 2023 Edgewood
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef LINEA_EXTENSION_PROCESSING_ACTION_H__
#define LINEA_EXTENSION_PROCESSING_ACTION_H__

#include <string> // for string

class SPDocument;

namespace Linea::XML {
class Node;
}

namespace Linea::Extension {

class ProcessingAction {
public:
    ProcessingAction(Linea::XML::Node* in_repr);
    ~ProcessingAction() = default;
    bool is_enabled();
    void run(SPDocument* doc);

    const std::string& get_action_name() const { return _action_name; }

private:
    Linea::XML::Node* _repr;
    std::string _action_name;
    std::string _pref;
    bool _pref_default = true;
};

} // namespace Linea::Extension

#endif /* LINEA_EXTENSION_PROCESSING_ACTION_H__ */
