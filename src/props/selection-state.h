// SPDX-License-Identifier: GPL-2.0-or-later
//
// SelectionState: one strongly-typed snapshot of everything the UI can show
// about the current selection, built in a single pass over the selected items.
//
// The struct fields, the Field enum, the delta diff and the per-item merge
// are all generated from the property tables (element-props.def,
// presentation-props.def, typography-props.def, object-props.def), so the
// read side can never drift from the tables.

#ifndef LINEA_PROPS_SELECTION_STATE_H
#define LINEA_PROPS_SELECTION_STATE_H

#include <bitset>
#include <cstdint>
#include <2geom/rect.h>

#include "props/accessors.h" // IWYU pragma: keep (readers used via LINEA_PROP macro expansion)
#include "ui/tools/tool-data.h"
#include "util/mixed-property.h"

class SPItem;

namespace Linea::Props {

// Strip the protective parentheses from a table column: LINEA_STRIP((x)) -> x
#define LINEA_STRIP(x) LINEA_STRIP_IMPL x
#define LINEA_STRIP_IMPL(...) __VA_ARGS__

// --- Field enum & delta -----------------------------------------------------

enum class Field : uint16_t {
#define LINEA_PROP(type, name, ...) name,
#define LINEA_PROP_RO(type, name, ...) name,
#include "props/element-props.def"
#include "props/object-props.def"
#include "props/presentation-props.def"
#include "props/typography-props.def"
#undef LINEA_PROP
#undef LINEA_PROP_RO
    counts,   // selection composition changed (drives panel visibility)
    geometry, // selection bounding box changed (drives size widget refresh)
    _count
};

// One dirty bit per field; Binder pushes only dirty fields to widgets.
using SelectionDelta = std::bitset<static_cast<size_t>(Field::_count)>;

// Equality for delta purposes: two Mixed properties are "equal" even if their
// representative first-values differ — the widget shows mixed either way.
template <typename T>
bool equal(const mixed_property<T>& a, const mixed_property<T>& b) {
    if (a.is_mixed() || b.is_mixed()) return a.is_mixed() && b.is_mixed();
    if (a.is_unset() || b.is_unset()) return a.is_unset() && b.is_unset();
    return a.value() == b.value();
}

// --- Selection composition ----------------------------------------------------

struct Counts {
    int objects = 0;
    int items = 0;
    int rectangles = 0;
    int ellipses = 0;
    int stars = 0;
    int spirals = 0;
    int polygon_paths = 0; // our own editable polygon object (similar to star)
    int polylines = 0;     // svg:polyline
    int polygons = 0;      // svg:polygon
    int paths = 0;
    int lines = 0;
    int groups = 0;
    int layers = 0;
    int svgs = 0;
    int pages = 0;
    int images = 0;
    int uses = 0; // svg:use clones
    int textual = 0;
    int flowtext = 0;
    int shape_inside = 0; // text flowed into a shape (shape-inside): kerning unsupported
    ToolEnum activeTool = ToolEnum::Invalid;
    bool text_tool_active = false;      // text tool is the current tool
    bool text_editing = false;          // text tool has a placed caret (an editable text)
    bool has_text_subselection = false; // text tool has an active span subselection
    bool operator == (const Counts&) const = default;
};

// Implemented in accessors.cpp (mirrors element-properties.cpp counting).
void merge_counts(Counts& counts, SPObject* item);

// --- State structs (generated fields) ---------------------------------------

struct ElementState {
#define LINEA_PROP(type, name, ...) mixed_property<type> name;
#define LINEA_PROP_RO(type, name, ...) mixed_property<type> name;
#include "props/element-props.def"
#undef LINEA_PROP
#undef LINEA_PROP_RO
    Counts count;
};

struct PresentationState {
#define LINEA_PROP(type, name, ...) mixed_property<type> name;
#define LINEA_PROP_RO(type, name, ...) mixed_property<type> name;
#include "props/presentation-props.def"
#undef LINEA_PROP
#undef LINEA_PROP_RO
};

// TypographyState is filled only when count.textual > 0, from the item scope
// the text tool dictates (whole objects or the active spans).
struct TypographyState {
#define LINEA_PROP(type, name, ...) mixed_property<type> name;
#define LINEA_PROP_RO(type, name, ...) mixed_property<type> name;
#include "props/typography-props.def"
#undef LINEA_PROP
#undef LINEA_PROP_RO
};

// ObjectState is filled for every selected object — unlike the item tables,
// its readers take SPObject* and so also fire for non-item objects (SPPage,
// the svg root).
struct ObjectState {
#define LINEA_PROP(type, name, ...) mixed_property<type> name;
#define LINEA_PROP_RO(type, name, ...) mixed_property<type> name;
#include "props/object-props.def"
#undef LINEA_PROP
#undef LINEA_PROP_RO
};

struct SelectionState {
    bool empty() const { return element.count.objects == 0; }
    bool someItems() const { return element.count.items > 0; }
    bool pageSelection() const {
        const auto& count = element.count;
        // Note: currently it is not possible to select more than one page
        return count.objects == 1 && count.pages == 1 || count.items == 1 && count.svgs == 1;
    }
    ElementState element;
    PresentationState style;
    TypographyState typography;
    ObjectState object;
    Geom::OptRect bbox; // selection bounding box in px (visual or geometric per preference)
    Geom::Point origin; // page origin applied to displayed geometry (from PageManager)
    uint64_t revision = 0;
};

// --- Per-item merge (generated from the reader column) ----------------------

inline void merge_item(SelectionState& state, SPObject* object) {
    merge_counts(state.element.count, object);

    // Object-level readers run for every selected object, items included;
    // non-item objects (SPPages are object-based) get no other properties.
#define LINEA_PROP(type, name, reader, ...) \
    if (auto v = LINEA_STRIP(reader)(object)) state.object.name.merge(std::move(*v));
#define LINEA_PROP_RO(type, name, reader) \
    if (auto v = LINEA_STRIP(reader)(object)) state.object.name.merge(std::move(*v));
#include "props/object-props.def"
#undef LINEA_PROP
#undef LINEA_PROP_RO

    auto item = cast<SPItem>(object);
    if (!item) return;

#define LINEA_PROP(type, name, reader, ...) \
    if (auto v = LINEA_STRIP(reader)(item)) state.element.name.merge(std::move(*v));
#define LINEA_PROP_RO(type, name, reader) \
    if (auto v = LINEA_STRIP(reader)(item)) state.element.name.merge(std::move(*v));
#include "props/element-props.def"
#undef LINEA_PROP
#undef LINEA_PROP_RO

#define LINEA_PROP(type, name, reader, ...) \
    if (auto v = LINEA_STRIP(reader)(item)) state.style.name.merge(std::move(*v));
#define LINEA_PROP_RO(type, name, reader) \
    if (auto v = LINEA_STRIP(reader)(item)) state.style.name.merge(std::move(*v));
#include "props/presentation-props.def"
#undef LINEA_PROP
#undef LINEA_PROP_RO

#define LINEA_PROP(type, name, reader, ...) \
    if (auto v = LINEA_STRIP(reader)(item)) state.typography.name.merge(std::move(*v));
#define LINEA_PROP_RO(type, name, reader) \
    if (auto v = LINEA_STRIP(reader)(item)) state.typography.name.merge(std::move(*v));
#include "props/typography-props.def"
#undef LINEA_PROP
#undef LINEA_PROP_RO
}

// --- Delta computation (generated) -------------------------------------------

inline SelectionDelta diff(const SelectionState& a, const SelectionState& b) {
    SelectionDelta d;
#define LINEA_PROP(type, name, ...) \
    if (!equal(a.element.name, b.element.name)) d.set(static_cast<size_t>(Field::name));
#define LINEA_PROP_RO(type, name, ...) \
    if (!equal(a.element.name, b.element.name)) d.set(static_cast<size_t>(Field::name));
#include "props/element-props.def"
#undef LINEA_PROP
#undef LINEA_PROP_RO

#define LINEA_PROP(type, name, ...) \
    if (!equal(a.style.name, b.style.name)) d.set(static_cast<size_t>(Field::name));
#define LINEA_PROP_RO(type, name, ...) \
    if (!equal(a.style.name, b.style.name)) d.set(static_cast<size_t>(Field::name));
#include "props/presentation-props.def"
#undef LINEA_PROP
#undef LINEA_PROP_RO

#define LINEA_PROP(type, name, ...) \
    if (!equal(a.typography.name, b.typography.name)) d.set(static_cast<size_t>(Field::name));
#define LINEA_PROP_RO(type, name, ...) \
    if (!equal(a.typography.name, b.typography.name)) d.set(static_cast<size_t>(Field::name));
#include "props/typography-props.def"
#undef LINEA_PROP
#undef LINEA_PROP_RO

#define LINEA_PROP(type, name, ...) \
    if (!equal(a.object.name, b.object.name)) d.set(static_cast<size_t>(Field::name));
#define LINEA_PROP_RO(type, name, ...) \
    if (!equal(a.object.name, b.object.name)) d.set(static_cast<size_t>(Field::name));
#include "props/object-props.def"
#undef LINEA_PROP
#undef LINEA_PROP_RO

    if (!(a.element.count == b.element.count)) d.set(static_cast<size_t>(Field::counts));
    // geometry covers the displayed x/y/w/h: bbox changes OR the page-origin
    // correction shifting where those values are measured from.
    if (a.bbox != b.bbox || a.origin != b.origin) d.set(static_cast<size_t>(Field::geometry));
    return d;
}

} // namespace Linea::Props

#endif // LINEA_PROPS_SELECTION_STATE_H
