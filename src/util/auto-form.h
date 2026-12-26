// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * This file defines types used to create a plan for an auto-generated panel.
 * The plan consists of FieldSpecs that describe the fields to be displayed
 * in the panel.
 *
 * AutoFormWidget can read this plan and create two-column data-driven UI.
 * To facilitate two-way binding, the plan also includes a typed member pointer
 * for each field that ties the field to a member of the parameter struct.
 */

#ifndef SEEN_UTIL_AUTO_FORM_H
#define SEEN_UTIL_AUTO_FORM_H

#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <variant>
#include <vector>

#include "colors/color.h"

namespace Linea::AutoForm {

/// Runtime value carried between a params struct and generated widgets.
using FieldValue = std::variant<
    double, int, bool, std::string, std::pair<double, double>, Linea::Colors::Color>;

/// Snapshot of all field values, parallel to the spec span (index ↔ position).
using FieldValues = std::vector<FieldValue>;

/// Declared kind of a field — filled in by specs() from the member pointer
/// type (and options), so plan declarations never state it redundantly.
enum class FieldType {
    Other,      // not specified
    Number,     // double
    Integer,    // int
    Boolean,    // bool
    Text,       // std::string, no options
    Enum,       // std::string with options
    Color,      // Linea::Colors::Color
    NumberPair, // two doubles via member + member2
};

/// Which stock widget a field is rendered with. Default means "the
/// canonical widget for the field's FieldType".
enum class WidgetHint {
    Default,
    SpinScale,
    NumberEdit,
    Combo,
    CheckBox,
    ColorButton,
    RadioToggle,
};

enum class LayoutHint {
    Default,
    Wide,
};

struct EnumOption {
    std::string_view id;
    std::string_view label; // translated at plan-definition time
    std::string_view icon;
};

/// Field is enabled/visible only while the referenced field holds `value`.
/// Empty `id` means "always" (unconditional).
struct Condition {
    std::string_view id;
    FieldValue value;
};

/// Declarative description of one generated form field. Display strings are
/// translated at plan-definition time — plans live in function-local statics,
/// so _() there runs after gettext is bound.
struct FieldSpec {
    // unique ID for the field (used for conditionals and internal tracking)
    std::string_view id;
    // label for the field (translated at plan-definition time)
    std::string_view label;
    // tooltip for the field (translated at plan-definition time)
    std::string_view tooltip;
    // declared field kind — filled in by specs() from the member pointer,
    // set explicitly only for hand-written (plan-less) specs
    FieldType type = FieldType::Other;
    // widget type for the field (if different from default)
    WidgetHint widget = WidgetHint::Default;
    // layout hint for the field
    LayoutHint layout = LayoutHint::Default;
    // min/max/step for number edit (in native value units)
    double min = 0.0, max = 100.0, step = 1.0;
    // precision for number edit (decimal fraction digits)
    int digits = 2;
    // multiply value by this before displaying
    double factor = 1.0;
    // inline prefixes inside the control: one for NumberEdit, two
    // (first/second) for NumberPair
    std::string_view prefix, prefix2;
    // units for number edit or caption for checkbox
    std::string_view suffix;
    bool logarithmic = false;            // SpinScale only
    std::span<const EnumOption> options; // Combo/RadioToggle only
    Condition enabledIf;
    Condition visibleIf;
    // If true, this field is only for settings section/popup
    bool settingsOnly = false;
};

/// FieldSpec plus the typed member pointer binding it to a params struct.
/// NumberPair fields bind a std::pair<double, double> member.
template <typename S>
struct FieldDef : FieldSpec {
    std::variant<
        double S::*, int S::*, bool S::*, std::string S::*, std::pair<double, double> S::*,
        Linea::Colors::Color S::*>
        member;
};

template <typename S>
using FieldPlan = std::vector<FieldDef<S>>;

/// The non-typed schema half of a plan, sliced once and cached per
/// (static) plan instance; `type` is filled in from the member pointer.
template <typename S>
const std::vector<FieldSpec>& specs(const FieldPlan<S>& plan) {
    static const std::vector<FieldSpec> cache = [&] {
        // FieldType implied by a def's member pointer and options.
        auto fieldType = [](const FieldDef<S>& def) {
            FieldType t = std::visit(
                [](auto member) -> FieldType {
                    using T = std::remove_cvref_t<std::invoke_result_t<decltype(member), S&>>;
                    if constexpr (std::is_same_v<T, int>)
                        return FieldType::Integer;
                    else if constexpr (std::is_same_v<T, bool>)
                        return FieldType::Boolean;
                    else if constexpr (std::is_same_v<T, std::string>)
                        return FieldType::Text;
                    else if constexpr (std::is_same_v<T, std::pair<double, double>>)
                        return FieldType::NumberPair;
                    else if constexpr (std::is_same_v<T, Linea::Colors::Color>)
                        return FieldType::Color;
                    else
                        return FieldType::Number;
                },
                def.member);
            return t == FieldType::Text && !def.options.empty() ? FieldType::Enum : t;
        };

        std::vector<FieldSpec> v;
        v.reserve(plan.size());
        for (const auto& def : plan) {
            FieldSpec spec = def;
            spec.type = fieldType(def);
            v.push_back(std::move(spec));
        }
        return v;
    }();
    return cache;
}

/// Whole struct → values snapshot (form construction and refresh).
template <typename S>
FieldValues read_values(const FieldPlan<S>& plan, const S& params) {
    FieldValues values;
    values.reserve(plan.size());
    for (const auto& def : plan) {
        values.push_back(
            std::visit([&](auto member) -> FieldValue { return params.*member; }, def.member));
    }
    return values;
}

/// One changed value → struct field. Returns false on unknown id or a
/// type that doesn't match the member.
template <typename S>
bool write_value(
    const FieldPlan<S>& plan, S& params, std::string_view id, const FieldValue& value) {
    for (auto& def : plan) {
        if (def.id != id) continue;
        return std::visit(
            [&](auto member) -> bool {
                using T = std::remove_cvref_t<std::invoke_result_t<decltype(member), S&>>;
                if (auto* v = std::get_if<T>(&value)) {
                    params.*member = *v;
                    return true;
                }
                return false;
            },
            def.member);
    }
    return false;
}

} // namespace Linea::AutoForm

#endif // SEEN_UTIL_AUTO_FORM_H
