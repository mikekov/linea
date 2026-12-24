// SPDX-License-Identifier: GPL-2.0-or-later
/* Authors:
 *   Krzysztof Kosiński <tweenk.pl@gmail.com>
 *   Jon A. Cruz <jon@joncruz.org>
 *
 * Copyright (C) 2009 Authors
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef LINEA_UI_TOOL_SELECTABLE_CONTROL_POINT_H
#define LINEA_UI_TOOL_SELECTABLE_CONTROL_POINT_H

#include "ui/tool/control-point.h"

namespace Linea::UI {

class ControlPointSelection;

/**
 * Desktop-bound selectable control object.
 */
class SelectableControlPoint : public ControlPoint {
public:
    ~SelectableControlPoint() override;

    bool selected() const;
    void updateState() { _setState(_state); }
    virtual Geom::Rect bounds() const { return Geom::Rect(position(), position()); }
    virtual void select(bool toselect);
    friend class NodeList;

protected:
    SelectableControlPoint(SPDesktop* d, const Geom::Point& initial_pos, SPAnchorType anchor,
                           Linea::CanvasItemCtrlType type, ControlPointSelection& sel,
                           Linea::CanvasItemGroup* group = nullptr);

    void _setState(State state) override;

    void dragged(Geom::Point& new_pos, const MotionEvent& event) override;
    bool grabbed(const MotionEvent& event) override;
    bool dragStarted() override;
    void ungrabbed(const ButtonReleaseEvent* event) override;
    bool clicked(const ButtonReleaseEvent& event) override;

    ControlPointSelection& _selection;

private:
    void _takeSelection();
};

} // namespace Linea::UI

#endif // LINEA_UI_TOOL_SELECTABLE_CONTROL_POINT_H
