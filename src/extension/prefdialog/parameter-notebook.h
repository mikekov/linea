// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef INK_EXTENSION_PARAMNOTEBOOK_H_SEEN
#define INK_EXTENSION_PARAMNOTEBOOK_H_SEEN

/** \file
 * Notebook parameter for extensions.
 */

/*
 * Author:
 *   Johan Engelen <johan@shouraizou.nl>
 *   Jon A. Cruz <jon@joncruz.org>
 *
 * Copyright (C) 2006 Author
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include <glibmm/ustring.h>

#include "parameter.h"

class QWidget;

namespace Linea {
namespace Extension {

class Extension;

/** A class to represent a notebook parameter of an extension. */
class ParamNotebook : public InxParameter {
private:
    /** Internal value. */
    Glib::ustring _value;

    /**
     * A class to represent the pages of a notebook parameter of an extension.
     */
    class ParamNotebookPage : public InxParameter {
        friend class ParamNotebook;

    public:
        ParamNotebookPage(Linea::XML::Node* xml, Linea::Extension::Extension* ext);

        QWidget* get_widget(sigc::signal<void()>* changeSignal) override;

        // ParamNotebookPage is not a real parameter (it has no value), so make sure it does not return one
        std::string value_to_string() const override { return ""; };
    }; /* class ParamNotebookPage */

public:
    ParamNotebook(Linea::XML::Node* xml, Linea::Extension::Extension* ext);

    QWidget* get_widget(sigc::signal<void()>* changeSignal) override;

    /** The notebook has no label; its gui-text is a placeholder and page names go on the tabs. */
    const char* get_label() const override { return nullptr; }

    std::string value_to_string() const override;
    void string_to_value(const std::string& in) override;

    const Glib::ustring& get() { return _value; }
    const Glib::ustring& set(const int in);

}; /* class ParamNotebook */

} // namespace Extension
} // namespace Linea

#endif /* INK_EXTENSION_PARAMNOTEBOOK_H_SEEN */
