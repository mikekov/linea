// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Factory for SPObject tree
 *
 * Authors:
 *   Markus Engel
 *
 * Copyright (C) 2013 Authors
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef SP_FACTORY_SEEN
#define SP_FACTORY_SEEN

#include <string>

class SPObject;

namespace Inkscape {
namespace XML {
class Node;
}
} // namespace Inkscape

struct SPFactory {
    static SPObject* createObject(const std::string& id);
    static bool supportsType(const std::string& id);
};

struct NodeTraits {
    static std::string get_type_string(const Inkscape::XML::Node& node);
};

#endif
