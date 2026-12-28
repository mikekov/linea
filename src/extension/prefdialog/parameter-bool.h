// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef SEEN_INK_EXTENSION_PARAMBOOL_H
#define SEEN_INK_EXTENSION_PARAMBOOL_H
/*
 * Copyright (C) 2005-2007 Authors:
 *   Ted Gould <ted@gould.cx>
 *   Johan Engelen <johan@shouraizou.nl> *
 *   Jon A. Cruz <jon@joncruz.org>
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "parameter.h"

class QWidget;

namespace Linea {
namespace XML {
class Node;
}

namespace Extension {

/**
 * A boolean parameter.
 */
class ParamBool : public InxParameter {
public:
    ParamBool(Linea::XML::Node* xml, Linea::Extension::Extension* ext);

    /**
     * Returns the current state/value.
     */
    bool get() const;

    /**
     * A function to set the state/value.
     * This function sets the internal value, but it also sets the value
     * in the preferences structure.  To put it in the right place pref_name() is used.
     *
     * @param  in   The value to set to
     */
    bool set(bool in);

    /**
     * Creates a bool check button for a bool parameter.
     */
    QWidget* get_widget(sigc::signal<void()>* changeSignal) override;

    /** The check button displays the parameter text itself; there is no separate label. */
    const char* get_label() const override { return nullptr; }

    /**
     * Appends 'true' or 'false'.
     * @todo investigate. Returning a value that can then be appended would probably work better/safer.
     */
    std::string value_to_string() const override;
    void string_to_value(const std::string& in) override;
    Value value() const override { return get(); }

private:
    /** Internal value. */
    bool _value = true;
};

} // namespace Extension
} // namespace Linea

#endif // SEEN_INK_EXTENSION_PARAMBOOL_H
