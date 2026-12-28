// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Copyright (C) 2005-2007 Authors:
 *   Ted Gould <ted@gould.cx>
 *   Johan Engelen <johan@shouraizou.nl> *
 *   Jon A. Cruz <jon@joncruz.org>
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef INK_EXTENSION_PARAMINT_H_SEEN
#define INK_EXTENSION_PARAMINT_H_SEEN

#include "parameter.h"

class QWidget;

namespace Linea {

namespace XML {
class Node;
} // namespace XML

namespace Extension {

class ParamInt : public InxParameter {
public:
    enum AppearanceMode { DEFAULT, FULL };

    ParamInt(Linea::XML::Node* xml, Linea::Extension::Extension* ext);

    /** Returns \c _value. */
    int get() const { return _value; }
    int set(int in);

    int max() { return _max; }
    int min() { return _min; }

    QWidget* get_widget(sigc::signal<void()>* changeSignal) override;

    std::string value_to_string() const override;
    void string_to_value(const std::string& in) override;
    Value value() const override { return get(); }

private:
    /** Internal value. */
    int _value = 0;

    /** limits */
    // TODO: do these defaults make sense or should we be unbounded by default?
    int _min = 0;
    int _max = 10;

    /** appearance mode **/
    AppearanceMode _mode = DEFAULT;
};

} // namespace Extension
} // namespace Linea

#endif /* INK_EXTENSION_PARAMINT_H_SEEN */
