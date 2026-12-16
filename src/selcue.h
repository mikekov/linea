// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef SEEN_SP_SELCUE_H
#define SEEN_SP_SELCUE_H

/*
 * Helper object for showing selected items
 *
 * Authors:
 *   bulia byak <bulia@users.sf.net>
 *   Carl Hetherington <inkscape@carlh.net>
 *
 * Copyright (C) 2004 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include <cstddef>
#include <memory>
#include <vector>
#include <sigc++/sigc++.h>
#include <2geom/rect.h>

#include "display/control/canvas-item-ptr.h"
#include "preferences.h"

class SPDesktop;

namespace Inkscape {

class CanvasItem;
class CanvasItemCtrl;
class CanvasItemRect;

class Selection;

class SelCue {
public:
    SelCue(SPDesktop* desktop);
    ~SelCue();

    enum Type { NONE, MARK, BBOX };

    void setBboxesVisible(bool visible);
    // Temporarily hide the cue marks, e.g. while a drag is in progress.
    // Does not change the visibility preference (_bboxes_visible).
    void setBboxesSuppressed(bool suppressed);

private:
    class BoundingBoxPrefsObserver : public Preferences::Observer {
    public:
        BoundingBoxPrefsObserver(SelCue& sel_cue);

        void notify(const Preferences::Entry& val) override;

    private:
        SelCue& _sel_cue;
    };

    friend class Inkscape::SelCue::BoundingBoxPrefsObserver;

    void _updateItemBboxes();
    void _updateItemBboxes(Inkscape::Preferences* prefs);
    void _updateItemBboxes(int mode, int prefs_bbox);
    void _newItemBboxes();
    void _newItemLines();
    void _newTextBaselines();
    void _boundingBoxPrefsChanged(int prefs_bbox);

    bool _bboxes_visible = true;
    bool _bboxes_suppressed = false;
    SPDesktop* _desktop;
    Selection* _selection;
    sigc::connection _sel_changed_connection;
    sigc::connection _sel_modified_connection;

    struct ItemCue {
        int mode = MARK;
        CanvasItemPtr<CanvasItemCtrl> mark_bl;
        CanvasItemPtr<CanvasItemCtrl> mark_tr;
        CanvasItemPtr<CanvasItemRect> bbox;

        ItemCue(SPDesktop* desktop, int mode, const Geom::Rect& bbox, bool visible);
        void update(const Geom::OptRect& bbox, bool visible);
    };
    std::vector<ItemCue> _item_cues;
    std::vector<CanvasItemPtr<CanvasItem>> _text_baselines;
    std::vector<CanvasItemPtr<CanvasItem>> _item_lines;

    BoundingBoxPrefsObserver _bounding_box_prefs_observer;
};

} // namespace Inkscape

#endif
