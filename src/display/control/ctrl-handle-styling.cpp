// SPDX-License-Identifier: GPL-2.0-or-later
#include "ctrl-handle-styling.h"

#include <cstring>
#include <functional>
#include <optional>
#include <ranges>
#include <string_view>
#include <boost/functional/hash.hpp>
#include <glibmm/fileutils.h>
#include <glibmm/i18n.h>
#include <glibmm/regex.h>

#include "3rdparty/libcroco/src/cr-doc-handler.h"
#include "3rdparty/libcroco/src/cr-parser.h"
#include "3rdparty/libcroco/src/cr-rgb.h"
#include "3rdparty/libcroco/src/cr-selector.h"
#include "3rdparty/libcroco/src/cr-string.h"
#include "3rdparty/libcroco/src/cr-term.h"
#include "3rdparty/libcroco/src/cr-utils.h"
#include "colors/color.h"
#include "colors/utils.h"        // SP_RGBA32_*_U
#include "display/cairo-utils.h" // argb32_from_rgba()
#include "display/control/canvas-item-enums.h"
#include "io/resource.h"
#include "util/delete-with.h"
using Inkscape::Util::delete_with;

namespace Inkscape::Handles {
namespace {

/**
 * State needed for parsing (between functions).
 */
struct ParsingState {
    Css& result;
    std::vector<std::pair<Style*, int>> selected_handles;

    // var(--name) references awaiting resolution; resolved once all
    // stylesheets have been parsed so custom property values from any
    // file (or from later rules) are taken into account.
    struct DeferredVar {
        Style* handle;
        std::string args;
        CRParsingLocation location;
        std::function<void(const CRTerm*)> apply;
    };
    std::vector<DeferredVar> deferred_vars;
};

/**
 * Get the parsing state from the document handler.
 */
ParsingState& get_parsing_state(CRDocHandler* a_handler) {
    return *reinterpret_cast<ParsingState*>(a_handler->app_data);
}

/**
 * Conversion maps for ctrl types (CSS parsing).
 */
const std::unordered_map<std::string, CanvasItemCtrlType> ctrl_type_map = {
    // clang-format off
    {"*",                                      CANVAS_ITEM_CTRL_TYPE_DEFAULT},
    {".inkscape-adj-handle",                   CANVAS_ITEM_CTRL_TYPE_ADJ_HANDLE},
    {".inkscape-adj-skew",                     CANVAS_ITEM_CTRL_TYPE_ADJ_SKEW},
    {".inkscape-adj-rotate",                   CANVAS_ITEM_CTRL_TYPE_ADJ_ROTATE},
    {".inkscape-adj-center",                   CANVAS_ITEM_CTRL_TYPE_ADJ_CENTER},
    {".inkscape-adj-salign",                   CANVAS_ITEM_CTRL_TYPE_ADJ_SALIGN},
    {".inkscape-adj-calign",                   CANVAS_ITEM_CTRL_TYPE_ADJ_CALIGN},
    {".inkscape-adj-malign",                   CANVAS_ITEM_CTRL_TYPE_ADJ_MALIGN},
    {".inkscape-anchor",                       CANVAS_ITEM_CTRL_TYPE_ANCHOR},
    {".inkscape-vp",                           CANVAS_ITEM_CTRL_TYPE_VP},
    {".inkscape-point",                        CANVAS_ITEM_CTRL_TYPE_POINT},
    {".inkscape-rotate",                      CANVAS_ITEM_CTRL_TYPE_ROTATE},
    {".inkscape-margin",                      CANVAS_ITEM_CTRL_TYPE_MARGIN},
    {".inkscape-center",                      CANVAS_ITEM_CTRL_TYPE_CENTER},
    {".inkscape-sizer",                       CANVAS_ITEM_CTRL_TYPE_SIZER},
    {".inkscape-shaper",                      CANVAS_ITEM_CTRL_TYPE_SHAPER},
    {".inkscape-marker",                      CANVAS_ITEM_CTRL_TYPE_MARKER},
    {".inkscape-lpe",                         CANVAS_ITEM_CTRL_TYPE_LPE},
    {".inkscape-node-control",                CANVAS_ITEM_CTRL_TYPE_NODE_CONTROL},
    {".inkscape-node-auto",                   CANVAS_ITEM_CTRL_TYPE_NODE_AUTO},
    {".inkscape-node-cusp",                   CANVAS_ITEM_CTRL_TYPE_NODE_CUSP},
    {".inkscape-node-smooth",                 CANVAS_ITEM_CTRL_TYPE_NODE_SMOOTH},
    {".inkscape-node-symmetrical",            CANVAS_ITEM_CTRL_TYPE_NODE_SYMMETRICAL},
    {".inkscape-node-end",                    CANVAS_ITEM_CTRL_TYPE_NODE_END},
    {".inkscape-mesh",                        CANVAS_ITEM_CTRL_TYPE_MESH},
    {".inkscape-invisible",                   CANVAS_ITEM_CTRL_TYPE_INVISIPOINT},
    {".inkscape-guide-handle",                CANVAS_ITEM_CTRL_TYPE_GUIDE_HANDLE},
    {".inkscape-pointer",                     CANVAS_ITEM_CTRL_TYPE_POINTER},
    {".inkscape-move",                        CANVAS_ITEM_CTRL_TYPE_MOVE},
    {".inkscape-selcue",                      CANVAS_ITEM_CTRL_TYPE_SELCUE},
    {".inkscape-selcue-2",                    CANVAS_ITEM_CTRL_TYPE_SELCUE_2},
    {".inkscape-filter-blur",                 CANVAS_ITEM_CTRL_TYPE_FILTER_BLUR},
    {".inkscape-selection-rect",              RUBBERBAND_RECT},
    {".inkscape-selection-lasso",             RUBBERBAND_TOUCHPATH},
    {".inkscape-selection-path.selector",     RUBBERBAND_TOUCHPATH_SELECT},
    {".inkscape-selection-path.eraser",       RUBBERBAND_TOUCHPATH_ERASER},
    {".inkscape-selection-path.paint-bucket", RUBBERBAND_TOUCHPATH_FLOOD},
    {".inkscape-selection-touchrect",         RUBBERBAND_TOUCHRECT},
    {".inkscape-selection-deselect",          RUBBERBAND_DESELECT},
    {".inkscape-selection-deselect.selector", RUBBERBAND_TOUCHPATH_DESELECT},
    {".inkscape-selection-invert",            RUBBERBAND_INVERT},
    {".inkscape-selection-invert.selector",   RUBBERBAND_TOUCHPATH_INVERT},
    // clang-format on
};

/**
 * Conversion maps for ctrl shapes (CSS parsing).
 */
const std::unordered_map<std::string, CanvasItemCtrlShape> ctrl_shape_map = {
    // clang-format off
    {"'square'",           CANVAS_ITEM_CTRL_SHAPE_SQUARE},
    {"'rounded-square'",   CANVAS_ITEM_CTRL_SHAPE_RSQUARE},
    {"'rounded-square-dot'", CANVAS_ITEM_CTRL_SHAPE_RSQUARE_DOT},
    {"'diamond'",          CANVAS_ITEM_CTRL_SHAPE_DIAMOND},
    {"'circle'",           CANVAS_ITEM_CTRL_SHAPE_CIRCLE},
    {"'dotted-circle'",    CANVAS_ITEM_CTRL_SHAPE_DCIRCLE},
    {"'spade'",            CANVAS_ITEM_CTRL_SHAPE_SPADE},
    {"'paddle'",           CANVAS_ITEM_CTRL_SHAPE_PADDLE},
    {"'pin'",              CANVAS_ITEM_CTRL_SHAPE_PIN},
    {"'star'",             CANVAS_ITEM_CTRL_SHAPE_STAR},
    {"'triangle'",         CANVAS_ITEM_CTRL_SHAPE_TRIANGLE},
    {"'triangle-angled'",  CANVAS_ITEM_CTRL_SHAPE_TRIANGLE_ANGLED},
    {"'cross'",            CANVAS_ITEM_CTRL_SHAPE_CROSS},
    {"'plus'",             CANVAS_ITEM_CTRL_SHAPE_PLUS},
    {"'plus'",             CANVAS_ITEM_CTRL_SHAPE_PLUS},
    {"'pivot'",            CANVAS_ITEM_CTRL_SHAPE_PIVOT},
    {"'arrow'",            CANVAS_ITEM_CTRL_SHAPE_DARROW},
    {"'skew-arrow'",       CANVAS_ITEM_CTRL_SHAPE_SARROW},
    {"'curved-arrow'",     CANVAS_ITEM_CTRL_SHAPE_CARROW},
    {"'side-align'",       CANVAS_ITEM_CTRL_SHAPE_SALIGN},
    {"'corner-align'",     CANVAS_ITEM_CTRL_SHAPE_CALIGN},
    {"'middle-align'",     CANVAS_ITEM_CTRL_SHAPE_MALIGN},
    {"'corner-bl'",        CANVAS_ITEM_CTRL_SHAPE_CORNER_BL},
    {"'corner-tr'",        CANVAS_ITEM_CTRL_SHAPE_CORNER_TR}
    // clang-format on
};

/**
 * Pseudo-class only selectors that select all handles.
 */
const std::unordered_map<std::string, CanvasItemCtrlType> pseudo_only_map = {
    {":root", CANVAS_ITEM_CTRL_TYPE_DEFAULT},
};

struct Exception {
    Glib::ustring msg;
};

void log_error(const Glib::ustring& err, const CRParsingLocation& loc) {
    std::cerr << loc.line << ':' << loc.column << ": " << err << std::endl;
}

std::string_view trim(std::string_view sv) {
    while (!sv.empty() && g_ascii_isspace(sv.front())) {
        sv.remove_prefix(1);
    }
    while (!sv.empty() && g_ascii_isspace(sv.back())) {
        sv.remove_suffix(1);
    }
    return sv;
}

std::string get_string(const CRTerm* term) {
    const auto cstr = delete_with<g_free>(cr_term_to_string(term));
    if (!cstr) {
        throw Exception{_("Empty or improper value, skipped")};
    }
    return reinterpret_cast<char*>(cstr.get());
}

CanvasItemCtrlShape parse_shape(const CRTerm* term) {
    const auto str = get_string(term);
    const auto it = ctrl_shape_map.find(str);
    if (it == ctrl_shape_map.end()) {
        throw Exception{Glib::ustring::compose(_("Unrecognized shape '%1'"), str)};
    }
    return it->second;
}

uint32_t parse_rgb(const CRTerm* term) {
    const auto rgb = delete_with<cr_rgb_destroy>(cr_rgb_new());
    if (cr_rgb_set_from_term(rgb.get(), term) == CR_OK) {
        return Display::AssembleARGB32(255, rgb->red, rgb->green, rgb->blue);
    }
    // libcroco only understands classic CSS2 colors; our parser additionally
    // understands hwb(), lab(), lch(), oklab() and oklch().
    const auto str = get_string(term);
    if (auto color = Colors::Color::parse(str)) {
        const auto rgba = color->toRGBA();
        return Display::AssembleARGB32(255, SP_RGBA32_R_U(rgba), SP_RGBA32_G_U(rgba), SP_RGBA32_B_U(rgba));
    }
    throw Exception{Glib::ustring::compose(_("Unrecognized color '%1'"), str)};
}

float parse_opacity(const CRTerm* term) {
    const auto num = term->content.num;
    if (!num) {
        throw Exception{Glib::ustring::compose(_("Invalid opacity '%1'"), get_string(term))};
    }

    double value;
    if (num->type == NUM_PERCENTAGE) {
        value = num->val / 100.0f;
    } else if (num->type == NUM_GENERIC) {
        value = num->val;
    } else {
        throw Exception{Glib::ustring::compose(_("Invalid opacity units '%1'"), get_string(term))};
    }

    if (value > 1 || value < 0) {
        throw Exception{Glib::ustring::compose(_("Opacity '%1' out of range"), get_string(term))};
    }

    return value;
}

float parse_width(const CRTerm* term) {
    // Assuming px value only, which stays the same regardless of the size of the handles.
    const auto num = term->content.num;
    if (!num) {
        throw Exception{Glib::ustring::compose(_("Invalid width '%1'"), get_string(term))};
    }

    float value;
    if (num->type == NUM_LENGTH_PX) {
        value = static_cast<float>(num->val);
    } else {
        throw Exception{Glib::ustring::compose(_("Invalid width units '%1'"), get_string(term))};
    }

    return value;
}

float parse_scale(const CRTerm* term) {
    const auto num = term->content.num;
    if (!num) {
        throw Exception{Glib::ustring::compose(_("Invalid scale '%1'"), get_string(term))};
    }

    double value;
    if (num->type == NUM_PERCENTAGE) {
        value = num->val / 100.0f;
    } else if (num->type == NUM_GENERIC) {
        value = num->val;
    } else {
        throw Exception{Glib::ustring::compose(_("Invalid scale units '%1'"), get_string(term))};
    }

    if (value > 100 || value < 0) {
        throw Exception{Glib::ustring::compose(_("Scale '%1' out of range"), get_string(term))};
    }

    return value;
}

bool is_var_term(const CRTerm* term) {
    return term->type == TERM_FUNCTION && term->content.str && std::strcmp(term->content.str->stryng->str, "var") == 0;
}

/**
 * Resolve a var() argument string "--name[, fallback]" against the custom
 * properties collected on the handle. Returns a term parsed from the stored
 * value. Nested var() references are followed up to a small depth limit.
 */
using TermPtr = decltype(delete_with<cr_term_destroy>(std::declval<CRTerm*>()));

TermPtr resolve_var(const Style& handle, std::string_view args, int depth = 0) {
    if (depth > 4) {
        throw Exception{_("Too deeply nested var() reference")};
    }

    std::string_view name = args;
    std::string_view value;
    if (const auto comma = name.find(','); comma != std::string_view::npos) {
        value = name.substr(comma + 1);
        name = name.substr(0, comma);
    }
    name = trim(name);

    if (const auto it = handle.custom_props.find(std::string(name)); it != handle.custom_props.end()) {
        value = it->second();
    } else if (!(value = trim(value)).empty()) {
        // Use the fallback supplied to var().
    } else {
        throw Exception{Glib::ustring::compose(_("Unresolved custom property '%1'"), std::string(name))};
    }

    TermPtr resolved{
        cr_term_parse_expression_from_buf(reinterpret_cast<const guchar*>(std::string(value).c_str()), CR_UTF_8)};
    if (!resolved) {
        throw Exception{Glib::ustring::compose(_("Invalid custom property value '%1'"), std::string(value))};
    }
    if (is_var_term(resolved.get())) {
        const auto nested = delete_with<g_free>(cr_term_to_string(resolved->ext_content.func_param));
        return resolve_var(handle, nested ? reinterpret_cast<const char*>(nested.get()) : "", depth + 1);
    }
    return resolved;
}

template <auto parse, auto member>
auto setter = +[](CRDocHandler* handler, const CRTerm* term, bool important) {
    auto& state = get_parsing_state(handler);
    for (auto& [handle, specificity] : state.selected_handles) {
        const int spec = specificity + 100000 * important;
        if (is_var_term(term)) {
            const auto args = delete_with<g_free>(cr_term_to_string(term->ext_content.func_param));
            state.deferred_vars.push_back(
                {handle, args ? reinterpret_cast<const char*>(args.get()) : "", term->location,
                 [handle, spec](const CRTerm* resolved) { (handle->*member).setProperty(parse(resolved), spec); }});
        } else {
            (handle->*member).setProperty(parse(term), spec);
        }
    }
};

/**
 * Lookup table for setting properties.
 */
const std::unordered_map<std::string, void (*)(CRDocHandler*, const CRTerm*, bool)> property_map = {
    {"shape", setter<parse_shape, &Style::shape>},
    {"fill", setter<parse_rgb, &Style::fill>},
    {"stroke", setter<parse_rgb, &Style::stroke>},
    {"outline", setter<parse_rgb, &Style::outline>},
    {"opacity", setter<parse_opacity, &Style::opacity>},
    {"fill-opacity", setter<parse_opacity, &Style::fill_opacity>},
    {"stroke-opacity", setter<parse_opacity, &Style::stroke_opacity>},
    {"outline-opacity", setter<parse_opacity, &Style::outline_opacity>},
    {"stroke-width", setter<parse_width, &Style::stroke_width>},
    {"outline-width", setter<parse_width, &Style::outline_width>},
    {"scale", setter<parse_scale, &Style::scale>},
    {"size-extra", setter<parse_width, &Style::size_extra>},
    {"stroke-scale", setter<parse_scale, &Style::stroke_scale>},
    {"border-radius", setter<parse_width, &Style::radius>},
};

/**
 * Parses the CSS selector for handles.
 */
std::optional<std::pair<TypeState, int>> configure_selector(CRSelector* a_selector) {
    auto log_unrecognised = [&](const char* selector) {
        log_error(Glib::ustring::compose(_("Unrecognized selector '%1'"), selector), a_selector->location);
    };

    cr_simple_sel_compute_specificity(a_selector->simple_sel);
    int specificity = a_selector->simple_sel->specificity;

    // The last simple selector in the combinator chain is the subject;
    // anything before it must be a ".dark" context qualifier scoping the
    // rule to the dark canvas theme.
    auto tail = a_selector->simple_sel;
    bool dark = false;
    while (tail->next) {
        const auto str = delete_with<g_free>(cr_simple_sel_one_to_string(tail));
        const auto str_c = str ? reinterpret_cast<const char*>(str.get()) : "";
        if (std::string_view{str_c} != ".dark") {
            log_unrecognised(str_c);
            return {};
        }
        dark = true;
        tail = tail->next;
    }

    const auto tail_str = delete_with<g_free>(cr_simple_sel_one_to_string(tail));
    std::string selector_str = tail_str ? reinterpret_cast<const char*>(tail_str.get()) : "";
    // A ".dark" class compounded on the subject (":root.dark", "*.dark:hover")
    // is equivalent to the ancestor form.
    if (auto pos = selector_str.find(".dark");
        pos != std::string::npos && (pos + 5 == selector_str.size() || selector_str[pos + 5] == ':')) {
        selector_str.erase(pos, 5);
        dark = true;
    }

    if (const auto it = pseudo_only_map.find(selector_str); it != pseudo_only_map.end()) {
        TypeState selector{it->second};
        selector.dark = dark;
        return {{selector, specificity}};
    }
    const auto tokens = Glib::Regex::split_simple(":", selector_str.c_str());
    const auto type_it = tokens.empty() ? ctrl_type_map.end() : ctrl_type_map.find(tokens.front());
    if (type_it == ctrl_type_map.end()) {
        log_unrecognised(selector_str.c_str());
        return {};
    }

    auto selector = TypeState{type_it->second};
    selector.dark = dark;
    for (auto& tok : tokens | std::views::drop(1)) {
        if (tok == "*") {
            continue;
        } else if (tok == "selected") {
            selector.selected = true;
        } else if (tok == "hover") {
            specificity++;
            selector.hover = true;
        } else if (tok == "click") {
            specificity++;
            selector.click = true;
        } else {
            log_unrecognised(tok.c_str());
            return {};
        }
    }

    return {{selector, specificity}};
}

bool fits(const TypeState& selector, const TypeState& handle) {
    // Type must match for non-default selectors.
    if (selector.type != CANVAS_ITEM_CTRL_TYPE_DEFAULT && selector.type != handle.type) {
        return false;
    }
    // Any state set in selector must be set in handle.
    return !((selector.selected && !handle.selected) || (selector.hover && !handle.hover) ||
             (selector.click && !handle.click) || (selector.dark && !handle.dark));
}

/**
 * Selects fitting handles from all handles based on selector.
 */
void set_selectors(CRDocHandler* a_handler, CRSelector* a_selector, bool is_users) {
    auto& state = get_parsing_state(a_handler);
    while (a_selector) {
        if (const auto ret = configure_selector(a_selector)) {
            const auto& [selector, specificity] = *ret;
            for (auto& [handle, style] : state.result.style_map) {
                if (fits(selector, handle)) {
                    state.selected_handles.emplace_back(&style, specificity + 10000 * is_users);
                }
            }
        }
        a_selector = a_selector->next;
    }
}

template <bool is_users>
void set_selectors(CRDocHandler* a_handler, CRSelector* a_selector) {
    set_selectors(a_handler, a_selector, is_users);
}

/**
 * Parse and set the properties for selected handles.
 */
void set_properties(CRDocHandler* a_handler, CRString* a_name, CRTerm* a_value, gboolean a_important) {
    auto log_error_local = [&](const Glib::ustring& err) { log_error(err, a_value->location); };

    const auto property = cr_string_peek_raw_str(a_name);
    if (!property) {
        log_error_local(_("Empty or improper property, skipped."));
        return;
    }

    // Custom properties (--name) are stored on the selected handles and
    // resolved when referenced through var(--name) in later declarations.
    if (std::string_view{property}.starts_with("--")) {
        const auto value = delete_with<g_free>(cr_term_to_string(a_value));
        if (!value) {
            log_error_local(_("Empty or improper value, skipped."));
            return;
        }
        for (auto& [handle, specificity] : get_parsing_state(a_handler).selected_handles) {
            const auto [it, _] = handle->custom_props.try_emplace(property, std::string{});
            it->second.setProperty(reinterpret_cast<const char*>(value.get()), specificity + 100000 * a_important);
        }
        return;
    }

    const auto it = property_map.find(property);
    if (it == property_map.end()) {
        log_error_local(Glib::ustring::compose(_("Unrecognized property '%1'"), property));
        return;
    }

    try {
        it->second(a_handler, a_value, a_important);
    } catch (const Exception& e) {
        log_error_local(e.msg);
    }
}

/**
 * Clean-up for selected handles vector.
 */
void clear_selectors(CRDocHandler* a_handler, CRSelector* a_selector) {
    auto& state = get_parsing_state(a_handler);
    state.selected_handles.clear();
}

uint32_t combine_rgb_a(uint32_t rgb, float a) {
    EXTRACT_ARGB32(rgb, _, r, g, b)
    return Display::AssembleARGB32(r, g, b, a * 255);
}

} // namespace

uint32_t Style::getFill() const {
    return combine_rgb_a(fill(), fill_opacity() * opacity());
}

uint32_t Style::getStroke() const {
    return combine_rgb_a(stroke(), stroke_opacity() * opacity());
}

uint32_t Style::getOutline() const {
    return combine_rgb_a(outline(), outline_opacity() * opacity());
}

Css parse_css(const std::string& css_file_name) {
    Css result;

    for (int type_i = CANVAS_ITEM_CTRL_TYPE_DEFAULT; type_i < LAST_ITEM_CANVAS_ITEM_CTRL_TYPE; type_i++) {
        auto type = static_cast<CanvasItemCtrlType>(type_i);
        for (auto state_bits = 0; state_bits < 16; state_bits++) {
            bool selected = state_bits & (1 << 3);
            bool hover = state_bits & (1 << 2);
            bool click = state_bits & (1 << 1);
            bool dark = state_bits & (1 << 0);
            result.style_map[TypeState{type, selected, hover, click, dark}] = {};
        }
    }

    ParsingState state{result};

    auto sac = delete_with<cr_doc_handler_destroy>(cr_doc_handler_new());
    sac->app_data = &state;
    sac->property = set_properties;
    sac->end_selector = clear_selectors;

    auto parse = [&](IO::Resource::Domain domain) {
        const auto css_path = IO::Resource::get_path_string(domain, IO::Resource::UIS, css_file_name.c_str());
        if (Glib::file_test(css_path, Glib::FileTest::EXISTS)) {
            auto parser = delete_with<cr_parser_destroy>(
                cr_parser_new_from_file(reinterpret_cast<const unsigned char*>(css_path.c_str()), CR_UTF_8));
            cr_parser_set_sac_handler(parser.get(), sac.get());
            cr_parser_parse(parser.get());
        }
    };

    auto import = +[](CRDocHandler* a_handler, GList* a_media_list, CRString* a_uri, CRString* a_uri_default_ns,
                      CRParsingLocation* a_location) {
        g_return_if_fail(a_handler && a_uri && a_uri->stryng && a_uri->stryng->str);
        auto domain = IO::Resource::SYSTEM; // import files form installation folder
        auto fname = a_uri->stryng->str;
        const auto css_path = IO::Resource::get_path_string(domain, IO::Resource::UIS, fname);
        if (Glib::file_test(css_path, Glib::FileTest::EXISTS)) {
            auto parser = delete_with<cr_parser_destroy>(
                cr_parser_new_from_file(reinterpret_cast<const unsigned char*>(css_path.c_str()), CR_UTF_8));
            cr_parser_set_sac_handler(parser.get(), a_handler);
            cr_parser_parse(parser.get());
        }
    };

    sac->import_style = import;

    sac->start_selector = set_selectors<false>;
    parse(IO::Resource::SYSTEM);

    sac->start_selector = set_selectors<true>;
    parse(IO::Resource::USER);

    // Resolve var(--name) references now that every custom property has
    // been collected (later files, e.g. the user's, may retint variables
    // referenced earlier).
    for (auto& deferred : state.deferred_vars) {
        try {
            if (auto resolved = resolve_var(*deferred.handle, deferred.args)) {
                deferred.apply(resolved.get());
            }
        } catch (const Exception& e) {
            log_error(e.msg, deferred.location);
        }
    }

    return result;
}

} // namespace Inkscape::Handles
