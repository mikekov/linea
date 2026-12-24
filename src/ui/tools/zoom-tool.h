// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef LINEA_UI_TOOLS_ZOOM_TOOL_H
#define LINEA_UI_TOOLS_ZOOM_TOOL_H

/*
 * Handy zooming tool
 *
 * Authors:
 *   Lauris Kaplinski <lauris@kaplinski.com>
 *   Frank Felfe <innerspace@iname.com>
 *
 * Copyright (C) 1999-2002 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "ui/tools/tool-base.h"

namespace Linea::UI::Tools {

class ZoomTool : public ToolBase {
public:
    ZoomTool(SPDesktop* desktop);
    ~ZoomTool() override;

    bool root_handler(const CanvasEvent& event) override;

private:
    bool escaped = false;

    Modifiers::Modifier* mod_canvas_zoom_invert;
};

} // namespace Linea::UI::Tools

#endif // LINEA_UI_TOOLS_ZOOM_TOOL_H
