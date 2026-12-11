// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Inkscape::Debug::Event - event for debug tracing
 *
 * Authors:
 *   MenTaLguY <mental@rydia.net>
 *
 * Copyright (C) 2005 MenTaLguY
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef SEEN_INKSCAPE_DEBUG_EVENT_H
#define SEEN_INKSCAPE_DEBUG_EVENT_H

#include <memory>
#include <string>
#include <utility>

namespace Inkscape {

namespace Debug {

class Event {
public:
    virtual ~Event() = default;

    enum Category {
        CORE = 0,
        XML,
        SPOBJECT,
        DOCUMENT,
        REFCOUNT,
        EXTENSION,
        FINALIZERS,
        INTERACTION,
        CONFIGURATION,
        OTHER
    };
    enum { N_CATEGORIES = OTHER + 1 };

    struct PropertyPair {
    public:
        PropertyPair() = default;
        PropertyPair(const char* n, std::shared_ptr<std::string>&& v)
            : name(n)
            , value(std::move(v)) {}
        PropertyPair(const char* n, const char* v)
            : name(n)
            , value(std::make_shared<std::string>(v)) {}

        const char* name;
        std::shared_ptr<std::string> value;
    };

    static Category category() { return OTHER; }

    // To reduce allocations, we assume the name here is always allocated statically and will never
    // need to be deallocated.  It would be nice to be able to assert that during the creation of
    // the Event though.
    virtual const char* name() const = 0;
    virtual unsigned propertyCount() const = 0;
    virtual PropertyPair property(unsigned property) const = 0;

    virtual void generateChildEvents() const = 0;
};

} // namespace Debug

} // namespace Inkscape

#endif
