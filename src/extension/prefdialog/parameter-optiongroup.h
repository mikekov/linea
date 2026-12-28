// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef INK_EXTENSION_PARAMOPTIONGROUP_H_SEEN
#define INK_EXTENSION_PARAMOPTIONGROUP_H_SEEN

/** \file
 * extension parameter for options with multiple predefined value choices
 *
 * Currently implemented as either Gtk::CheckButton or Gtk::ComboBoxText
 */

/*
 * Authors:
 *   Johan Engelen <johan@shouraizou.nl>
 *   Jon A. Cruz <jon@joncruz.org>
 *
 * Copyright (C) 2006-2007 Johan Engelen
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include <vector>
#include <glibmm/ustring.h>

#include "parameter.h"

class QWidget;

namespace Linea {
namespace Extension {

class Extension;

// \brief  A class to represent an optiongroup (option with multiple predefined value choices) parameter of an extension
class ParamOptionGroup : public InxParameter {
public:
    enum AppearanceMode { RADIOBUTTON, COMBOBOX };

    ParamOptionGroup(Linea::XML::Node* xml, Linea::Extension::Extension* ext);
    ~ParamOptionGroup() override;

    QWidget* get_widget(sigc::signal<void()>* changeSignal) override;

    std::string value_to_string() const override;
    void string_to_value(const std::string& in) override;
    Value value() const override { return get().raw(); }

    Glib::ustring value_from_label(const Glib::ustring label);

    const Glib::ustring& get() const { return _value; }
    const Glib::ustring& set(const Glib::ustring& in);

    /**
     * @returns    true if text is a valid choice for this option group
     * @param text string value to check (this is an actual option value, not the user-visible option name!)
     */
    bool contains(const Glib::ustring text) const;

private:
    /** \brief  Internal value. */
    Glib::ustring _value;

    /** appearance mode **/
    AppearanceMode _mode = RADIOBUTTON;

    /* For internal use only. */
    class ParamOptionGroupOption : public InxParameter {
        friend class ParamOptionGroup;

    public:
        ParamOptionGroupOption(Linea::XML::Node* xml, Linea::Extension::Extension* ext,
                               const Linea::Extension::ParamOptionGroup* parent);

    private:
        Glib::ustring _value;
        Glib::ustring _text;
        bool _is_default = false;
    };

    std::vector<ParamOptionGroupOption*> choices; /**< List of available options for the option group */
}; /* class ParamOptionGroup */

} /* namespace Extension */
} /* namespace Linea */

#endif /*INK_EXTENSION_PARAMOPTIONGROUP_H_SEEN */
