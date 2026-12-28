// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Copyright (C) 2005-2007 Authors:
 *   Ted Gould <ted@gould.cx>
 *   Johan Engelen <johan@shouraizou.nl> *
 *   Jon A. Cruz <jon@joncruz.org>
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef INK_EXTENSION_PARAMSTRING_H_SEEN
#define INK_EXTENSION_PARAMSTRING_H_SEEN

#include <glibmm/ustring.h>

#include "parameter.h"

class QWidget;

namespace Linea::Extension {

class ParamString : public InxParameter {
public:
    enum AppearanceMode { DEFAULT, MULTILINE };

    ParamString(Linea::XML::Node* xml, Linea::Extension::Extension* ext);

    /** \brief  Returns \c _value, with a \i const to protect it. */
    const Glib::ustring& get() const { return _value; }
    const Glib::ustring& set(Glib::ustring in);

    QWidget* get_widget(sigc::signal<void()>* changeSignal) override;

    std::string value_to_string() const override;
    void string_to_value(const std::string& in) override;
    Value value() const override { return get().raw(); }

    void setMaxLength(int maxLength) { _max_length = maxLength; }
    int getMaxLength() { return _max_length; }

private:
    /** \brief  Internal value. */
    Glib::ustring _value;

    /** appearance mode **/
    AppearanceMode _mode = DEFAULT;

    /** \brief Maximum length of the string in characters (zero meaning unlimited). */
    int _max_length = 0;
};

} // namespace Linea::Extension

#endif /* INK_EXTENSION_PARAMSTRING_H_SEEN */
