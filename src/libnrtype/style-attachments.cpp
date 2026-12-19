// SPDX-License-Identifier: GPL-2.0-or-later
#include "style-attachments.h"

#include "display/drawing-text.h"
#include "object/sp-filter.h"
#include "object/sp-paint-server.h"

namespace Inkscape {
namespace Text {

void StyleAttachments::attachFilter(DrawingText* item, SPFilter* filter, size_t slot) {
    _filters.try_emplace({filter, slot}, filter).first->second.addItem(item, slot);
}

void StyleAttachments::attachFill(DrawingText* item, SPPaintServer* paintserver, const Geom::OptRect& bbox) {
    _patterns.try_emplace(paintserver, paintserver).first->second.addFill(item, bbox);
}

void StyleAttachments::attachStroke(DrawingText* item, SPPaintServer* paintserver, const Geom::OptRect& bbox) {
    _patterns.try_emplace(paintserver, paintserver).first->second.addStroke(item, bbox);
}

void StyleAttachments::unattachAll() {
    _filters.clear();
    _patterns.clear();
}

StyleAttachments::FilterEntry::FilterEntry(SPFilter* filter) {
    _filter = filter;
    _conn = _filter->connectRelease([this](auto) { _removeAllItems(); });
}

StyleAttachments::FilterEntry::~FilterEntry() {
    _removeAllItems();
    _conn.disconnect();
}

void StyleAttachments::FilterEntry::addItem(DrawingText* item, size_t slot) {
    _filter->show(item, slot);
    _items.emplace_back(item, slot);
}

void StyleAttachments::FilterEntry::_removeAllItems() {
    for (auto [item, slot] : _items) {
        _filter->hide(item, slot);
    }
    _items.clear();
}

StyleAttachments::PatternEntry::PatternEntry(SPPaintServer* paintserver) {
    _paintserver = paintserver;
    _conn = _paintserver->connectRelease([this](auto) { _removeAllItems(); });
}

StyleAttachments::PatternEntry::~PatternEntry() {
    _removeAllItems();
    _conn.disconnect();
}

void StyleAttachments::PatternEntry::addFill(DrawingText* item, const Geom::OptRect& bbox) {
    auto key = SPItem::display_key_new(1);
    auto pattern = _paintserver->show(item->drawing(), key, bbox);
    item->setFillPattern(pattern);
    _keys.emplace_back(key);
}

void StyleAttachments::PatternEntry::addStroke(DrawingText* item, const Geom::OptRect& bbox) {
    auto key = SPItem::display_key_new(1);
    auto pattern = _paintserver->show(item->drawing(), key, bbox);
    item->setStrokePattern(pattern);
    _keys.emplace_back(key);
}

void StyleAttachments::PatternEntry::_removeAllItems() {
    for (auto key : _keys) {
        _paintserver->hide(key);
    }
    _keys.clear();
}

} // namespace Text
} // namespace Inkscape
