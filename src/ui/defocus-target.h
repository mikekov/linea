// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef LINEA_UI_DEFOCUS_TARGET_H
#define LINEA_UI_DEFOCUS_TARGET_H

namespace Linea::UI {

/**
 * Interface for objects that would like to be informed when another widget loses focus.
 */
class DefocusTarget {
public:
    virtual void onDefocus() = 0;

protected:
    ~DefocusTarget() = default;
};

} // namespace Linea::UI

#endif // LINEA_UI_DEFOCUS_TARGET_H
