// SPDX-License-Identifier: GPL-2.0-or-later

#include "object-picker-tool.h"

#include "actions/actions-tools.h"
#include "object/sp-page.h"
#include "ui/widget/events/canvas-event.h"

namespace Linea::UI::Tools {

// label text size
static const auto fontsize = 12;
static const auto label_border = 4.0;

ObjectPickerTool::ObjectPickerTool(SPDesktop* desktop)
    : ToolBase(desktop, "/tools/picker", "object-pick.svg", false) {
    _zoom = desktop->signal_zoom_changed.connect([this](double) {
        // erase text; it doesn't scale well
        show_text(Geom::Point(), nullptr);
    });

    // create text label and its frame
    auto group = desktop->getCanvasTemp();
    _frame = make_canvasitem<CanvasItemRect>(group);
    _label = make_canvasitem<CanvasItemText>(group);

    _label->set_fontsize(fontsize);
    _label->set_fill(0x000000'ff);       // black text
    _label->set_background(0xffffff'bf); // white with some transparency
    _label->set_border(label_border);
    _label->set_visible(false);

    _frame->set_shadow(0x00000020, 1);
    _frame->set_stroke(0); // transparent
    _frame->set_visible(false);
}

ObjectPickerTool::~ObjectPickerTool() {
    ungrabCanvasEvents();
    signal_tool_switched.emit();
}

SPObject* get_item_at(SPDesktop* desktop, const Geom::Point& point) {
    SPObject* item = desktop->getItemAtPoint(point, false);
    if (item) return item;

    if (auto document = desktop->getDocument()) {
        auto pt = desktop->w2d(point);
        item = document->getPageManager().findPageAt(pt);
    }

    return item;
}

bool ObjectPickerTool::root_handler(const CanvasEvent& event) {
    auto handled = false;
    auto switch_back = false;
    auto desktop = _desktop;

    inspect_event(
        event,

        [&](const MotionEvent& event) {
            auto cursor = event.pos;
            auto item = get_item_at(desktop, cursor);
            show_text(cursor, item ? item->getId().data() : nullptr);
            auto msg =
                item ? Glib::ustring("Pick object <b>") + item->getId().c_str() + Glib::ustring("</b>") : "Pick objects.";
            _desktop->messageStack()->flash(INFORMATION_MESSAGE, msg);
        },

        [&](const ButtonPressEvent& event) {
            if (event.button != 1) return;

            auto cursor = event.pos;
            auto item = get_item_at(desktop, cursor);
            show_text(cursor, item ? item->getId().data() : nullptr);
            if (item) {
                // object picked
                if (!signal_object_picked.emit(item)) {
                    switch_back = true;
                }
            }
        },

        [&](const CanvasEvent& event) {});

    if (switch_back) {
        auto last = get_last_active_tool();
        if (!last.empty()) {
            set_active_tool(_desktop, last);
        }
        handled = true;
    }

    return handled || ToolBase::root_handler(event);
}

// Set label to show "text", move it above "cursor" on canvas
void ObjectPickerTool::show_text(const Geom::Point& cursor, const char* text) {
    _label->set_visible(false);
    _frame->set_visible(false);

    auto desktop = _desktop;
    if (!desktop || !text) return;

    auto position = desktop->w2d(Geom::Point(cursor.x(), cursor.y() - 2.5 * fontsize));

    _label->set_text(text);
    _label->set_coord(position);
    _label->set_visible(true);
    _label->update(false);

    // TODO: improve text positioning and/or drop shadow drawing
    auto box = Geom::Rect::from_xywh(position, CanvasItemText::measure_text(text, fontsize, label_border)
                                                 .dimensions() /
                                                 desktop->current_zoom());
    _frame->set_rect(box);
    _frame->set_visible(true);
}

} // namespace Linea::UI::Tools
