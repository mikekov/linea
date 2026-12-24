// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef LINEA_UI_TOOLS_ARC_TOOl_H
#define LINEA_UI_TOOLS_ARC_TOOl_H

/*
 * Ellipse drawing context
 *
 * Authors:
 *   Mitsuru Oka
 *   Lauris Kaplinski <lauris@kaplinski.com>
 *
 * Copyright (C) 2000-2002 Lauris Kaplinski
 * Copyright (C) 2000-2001 Ximian, Inc.
 * Copyright (C) 2002 Mitsuru Oka
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "object/weakptr.h"
#include "ui/tools/tool-base.h"

class SPItem;
class SPGenericEllipse;
namespace Linea {
class Selection;
}

namespace Linea::UI::Tools {

class ArcTool : public ToolBase {
public:
    ArcTool(SPDesktop* desktop);
    ~ArcTool() override;

    bool root_handler(const CanvasEvent& event) override;
    bool item_handler(SPItem* item, const CanvasEvent& event) override;

private:
    SPWeakPtr<SPGenericEllipse> arc;

    Geom::Point center;

    sigc::connection sel_changed_connection;

    void selection_changed(Selection* selection);

    void drag(const Geom::Point& pt, unsigned state);
    void finishItem();
    void cancel();
};

} // namespace Linea::UI::Tools

#endif // LINEA_UI_TOOLS_ARC_TOOl_H
