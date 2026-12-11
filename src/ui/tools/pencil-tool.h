// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef INKSCAPE_UI_TOOLS_PENCIL_TOOl_H
#define INKSCAPE_UI_TOOLS_PENCIL_TOOl_H

/** \file
 * PencilTool: a context for pencil tool events
 *//*
 * Authors: see git history
 *
 * Copyright (C) 2018 Authors
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "freehand-base.h"

class SPShape;

#define SP_IS_PENCIL_CONTEXT(obj) \
    (dynamic_cast<const Inkscape::UI::Tools::PencilTool*>((const Inkscape::UI::Tools::ToolBase*)obj) != NULL)

namespace Inkscape {
struct ButtonPressEvent;
struct MotionEvent;
struct ButtonReleaseEvent;
struct KeyPressEvent;
struct KeyReleaseEvent;
struct ExtendedInput;
} // namespace Inkscape

namespace Inkscape::UI::Tools {

enum PencilState {
    SP_PENCIL_CONTEXT_IDLE,
    SP_PENCIL_CONTEXT_ADDLINE,
    SP_PENCIL_CONTEXT_FREEHAND,
    SP_PENCIL_CONTEXT_SKETCH
};

/**
 * PencilTool: a context for pencil tool events
 */
class PencilTool : public FreehandBase {
public:
    PencilTool(SPDesktop* desktop);
    ~PencilTool() override;

    Geom::Point p_array[16];
    std::vector<Geom::Point> ps;
    std::vector<Geom::Point> points;
    void addPowerStrokePencil();
    void powerStrokeInterpolate(const Geom::Path path);
    Geom::Piecewise<Geom::D2<Geom::SBasis>> sketch_interpolation; // the current proposal from the sketched paths
    unsigned sketch_n = 0;                                        // number of sketches done

protected:
    bool root_handler(const CanvasEvent& event) override;

private:
    bool _handleButtonPress(const ButtonPressEvent& event);
    bool _handleMotionNotify(const MotionEvent& event);
    bool _handleButtonRelease(const ButtonReleaseEvent& event);
    bool _handleKeyPress(const KeyPressEvent& event);
    bool _handleKeyRelease(const KeyReleaseEvent& event);
    void _setStartpoint(const Geom::Point& p);
    void _setEndpoint(const Geom::Point& p);
    void _finishEndpoint();
    void _addFreehandPoint(const Geom::Point& p, guint state, bool last);
    void _fitAndSplit();
    void _interpolate();
    void _sketchInterpolate();
    void _extinput(const ExtendedInput& ext);
    void _cancel();
    void _endpointSnap(Geom::Point& p, const guint state);
    std::vector<Geom::Point> _wps;
    Geom::PathVector _pressure_curve;
    Geom::Point _req_tangent;
    bool _is_drawing = false;
    PencilState _state = SP_PENCIL_CONTEXT_IDLE;
    int _npoints = 0;

    Modifiers::Modifier* mod_freehand_angle_snapping;
    Modifiers::Modifier* mod_freehand_dot;
    Modifiers::Modifier* mod_move_no_snapping;
    Modifiers::Modifier* mod_pencil_sketch;
    Modifiers::Modifier* mod_select_add_to;
};

} // namespace Inkscape::UI::Tools

#endif // INKSCAPE_UI_TOOLS_PENCIL_TOOl_H
