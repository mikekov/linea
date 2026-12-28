// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Gio::Actions for changing the canvas display mode. Tied to a particular LineaWindow.
 *
 * Copyright (C) 2020 Tavmjong Bah
 *
 * The contents of this file may be used under the GNU General Public License Version 2 or later.
 *
 */

#include "actions-canvas-mode.h"

#include <QActionGroup>
#include <array>
#include <iostream>
#include <giomm.h> // Not <gtkmm.h>! To eventually allow a headless version!
#include <glibmm/i18n.h>

#include "action-meta.h"
#include "action-registry.h"
#include "actions-helper.h"
#include "desktop.h"
#include "display/control/canvas-item-drawing.h"
#include "display/drawing.h" // Setting gray scale parameters.
#include "display/rendermode.h"
#include "linea-application.h"
#include "linea-window.h"
#include "ui/interface.h"
#include "ui/widget/canvas.h"

namespace {

/**
 * Toggle a render modifier flag on/off.
 */
void canvas_render_modifier_toggle(SPDesktop* desktop, Linea::RenderModifier flag) {
    if (!desktop) return;
    auto canvas = desktop->getCanvas();
    canvas->setRenderModifiers(canvas->renderModifiers() ^ flag);
}

bool get_canvas_no_filters(SPDesktop* desktop) {
    auto canvas = desktop ? desktop->getCanvas() : nullptr;
    return canvas && (canvas->renderModifiers() & Linea::RenderModifier::NO_FILTERS);
}

bool get_canvas_enhanced_lines(SPDesktop* desktop) {
    auto canvas = desktop ? desktop->getCanvas() : nullptr;
    return canvas && (canvas->renderModifiers() & Linea::RenderModifier::VISIBLE_HAIRLINES);
}

/**
 * Toggle between normal and outline modes.
 */
void canvas_display_mode_toggle(SPDesktop* desktop) {
    if (!desktop) return;

    auto canvas = desktop->getCanvas();
    if (canvas->renderMode() == Linea::RenderMode::NORMAL) {
        canvas->setOutlineRenderMode();
    } else {
        canvas->setNormalRenderMode();
    }
}

void canvas_display_mode_normal(SPDesktop* desktop) {
    if (!desktop) return;

    auto canvas = desktop->getCanvas();
    canvas->setNormalRenderMode();
}

void canvas_display_mode_outline(SPDesktop* desktop) {
    if (!desktop) return;

    auto canvas = desktop->getCanvas();
    canvas->setOutlineRenderMode();
}

bool get_canvas_outline_mode(SPDesktop* desktop) {
    auto canvas = desktop ? desktop->getCanvas() : nullptr;
    return canvas && canvas->renderMode() == Linea::RenderMode::OUTLINE;
}

/**
 * Set split mode.
 */
#if 0
void
canvas_split_mode(int value, LineaWindow *win)
{
    if (value < 0 || value >= (int)Linea::SplitMode::size) {
        show_output("canvas_split_mode: value out of bound! : " + Glib::ustring::format(value));
        return;
    }

    auto action = win->lookup_action("canvas-split-mode");
    if (!action) {
        show_output("canvas_split_mode: action 'canvas-split-mode' missing!");
        return;
    }

    auto saction = std::dynamic_pointer_cast<Gio::SimpleAction>(action);
    if (!saction) {
        show_output("canvas_split_mode: action 'canvas-split-mode' not SimpleAction!");
        return;
    }

    // If split mode is already set to the requested mode, turn it off.
    int old_value = -1;
    saction->get_state(old_value);
    if (value == old_value) {
        value = (int)Linea::SplitMode::NORMAL;
    }

    saction->change_state(value);

    SPDesktop* dt = win->get_desktop();
    auto canvas = dt->getCanvas();
    canvas->set_split_mode(Linea::SplitMode(value));
}
#endif

void canvas_split_mode(SPDesktop* desktop, Linea::SplitMode mode) {
    if (!desktop) return;
    auto canvas = desktop->getCanvas();
    canvas->set_split_mode(mode);
}

/**
 * Set gray scale for canvas.
 */
void canvas_color_mode_gray(SPDesktop* desktop) {
    if (!desktop) return;
    Linea::Preferences* prefs = Linea::Preferences::get();
    gdouble r = prefs->getDoubleLimited("/options/rendering/grayscale/red-factor", 0.21, 0.0, 1.0);
    gdouble g = prefs->getDoubleLimited("/options/rendering/grayscale/green-factor", 0.72, 0.0, 1.0);
    gdouble b = prefs->getDoubleLimited("/options/rendering/grayscale/blue-factor", 0.072, 0.0, 1.0);
    gdouble grayscale_value_matrix[20] = {r, g, b, 0, 0, r, g, b, 0, 0, r, g, b, 0, 0, 0, 0, 0, 1, 0};
    desktop->getCanvasDrawing()->get_drawing()->setGrayscaleMatrix(grayscale_value_matrix);
}

/**
 * Toggle Gray scale on/off.
 */
void canvas_color_mode_toggle(SPDesktop* desktop) {
    if (!desktop) return;
    auto canvas = desktop->getCanvas();
    auto mode = canvas->get_color_mode();
    canvas->set_color_mode(mode == Linea::ColorMode::GRAYSCALE ? Linea::ColorMode::NORMAL
                                                                  : Linea::ColorMode::GRAYSCALE);
}

static Linea::CanvasItemDrawing* get_drawing(SPDesktop* desktop) {
    return desktop ? desktop->getCanvasDrawing() : nullptr;
}
/**
 * Toggle pixel preview (drawing rendered at a capped resolution) on/off.
 */
void canvas_pixel_preview_toggle(SPDesktop* desktop) {
    auto drawing = get_drawing(desktop);
    if (!drawing) return;
    drawing->set_pixel_preview(!drawing->get_pixel_preview());
}

void canvas_pixel_preview_off(SPDesktop* desktop) {
    auto drawing = get_drawing(desktop);
    if (!drawing) return;
    drawing->set_pixel_preview(false);
}

/**
 * Turn on pixel preview (1.0 = 100%, 2.0 = 200%).
 */
void canvas_pixel_preview_cap(SPDesktop* desktop, double cap) {
    auto drawing = get_drawing(desktop);
    if (!drawing) return;
    drawing->set_pixel_preview(true);
    drawing->set_pixel_preview_cap(cap);
}

bool get_canvas_pixel_preview(SPDesktop* desktop) {
    auto drawing = get_drawing(desktop);
    return drawing && drawing->get_pixel_preview();
}

bool get_canvas_pixel_preview_off(SPDesktop* desktop) {
    auto drawing = get_drawing(desktop);
    return !drawing || !drawing->get_pixel_preview();
}

bool get_canvas_pixel_preview_100(SPDesktop* desktop) {
    auto drawing = get_drawing(desktop);
    return drawing && drawing->get_pixel_preview() && drawing->get_pixel_preview_cap() == 1.0;
}

bool get_canvas_pixel_preview_200(SPDesktop* desktop) {
    auto drawing = get_drawing(desktop);
    return drawing && drawing->get_pixel_preview() && drawing->get_pixel_preview_cap() == 2.0;
}

/**
 * Toggle Color management on/off.
 */
void canvas_color_manage_toggle(SPDesktop* desktop) {
    if (!desktop) return;

    auto canvas = desktop->getCanvas();
    auto state = !canvas->get_cms_active();

    // Save value as a preference
    Linea::Preferences* prefs = Linea::Preferences::get();
    prefs->setBool("/options/displayprofile/enable", state);

    canvas->set_cms_active(state);
    canvas->redraw_all();
}

} // namespace

const Glib::ustring SECTION = NC_("Action Section", "Canvas Display");

static auto canvas_mode_entries = std::to_array<ActionSpec<SPDesktop*>>({
    // clang-format off
    {"canvas-display-mode-normal",          N_("Set Normal Display Mode"),             SECTION,    N_("Use normal rendering mode"), nullptr,
        [](auto desktop) { canvas_display_mode_normal(desktop); }},
    {"canvas-display-mode-outline",         N_("Set Outline Display Mode"),            SECTION,    N_("Show only object outlines"), nullptr,
        [](auto desktop) { canvas_display_mode_outline(desktop); }},
    {"canvas-display-mode-no-filters",      N_("Disable Filter Rendering"),         SECTION,    N_("Do not render filters (for speed)"), nullptr,
        [](auto desktop) { canvas_render_modifier_toggle(desktop, Linea::RenderModifier::NO_FILTERS); }, get_canvas_no_filters},
    {"canvas-display-mode-enhanced-lines",  N_("Render Enhanced Thin Lines"), SECTION,    N_("Ensure all strokes are displayed on screen as at least 1 pixel wide"), nullptr,
        [](auto desktop) { canvas_render_modifier_toggle(desktop, Linea::RenderModifier::VISIBLE_HAIRLINES); }, get_canvas_enhanced_lines},
    {"canvas-display-mode-toggle",          N_("Toggle Outline Mode"),              SECTION,    N_("Toggle between normal and outline modes"), nullptr,
        [](auto desktop) { canvas_display_mode_toggle(desktop); }, get_canvas_outline_mode},

#if 0
    // those can be eliminated
    {"canvas-split-mode-off",               N_("Split Mode: Normal"),               SECTION,    N_("Do not split canvas"), nullptr,
        [](auto desktop) { canvas_split_mode(desktop, Linea::SplitMode::NORMAL); }},
    {"canvas-split-mode-on",                N_("Split Mode: Split"),                SECTION,    N_("Render part of the canvas in outline mode"), nullptr,
        [](auto desktop) { canvas_split_mode(desktop, Linea::SplitMode::SPLIT); }},
    {"canvas-split-mode-xray",             N_("Split Mode: X-Ray"),                SECTION,    N_("Render a circular area in outline mode"), nullptr,
        [](auto desktop) { canvas_split_mode(desktop, Linea::SplitMode::XRAY); }},

    // ToDo: restore when they actually do something useful, or just eliminate them
    {"canvas-color-mode",                  N_("Color Mode"),                       SECTION,    N_("Toggle between normal and grayscale modes"), nullptr,
        [](auto desktop) { canvas_color_mode_toggle(desktop); }},
    //TODO
    {"canvas-color-manage",                N_("Color Managed Mode"),               SECTION,    N_("Toggle between normal and color managed modes"), nullptr,
        [](auto desktop) { canvas_color_manage_toggle(desktop); }},
#endif

    // this may not be needed
    {"canvas-pixel-preview-off",           N_("Disabled"),                         SECTION,    N_("Disable pixel preview rendering"), nullptr,
        [](auto desktop) { canvas_pixel_preview_off(desktop); }, get_canvas_pixel_preview_off,
        nullptr, nullptr, nullptr, N_("Pixel Preview: Off")},
});

static auto canvas_pixel_entries = std::to_array<ActionSpec<SPDesktop*>>({
    {"canvas-pixel-preview-toggle",        N_("Disabled"),             SECTION,    N_("Disable pixel preview rendering"), nullptr,
        [](auto desktop) { canvas_pixel_preview_toggle(desktop); }, get_canvas_pixel_preview_off,
        nullptr, nullptr, nullptr, N_("Pixel Preview: Toggle")},
    {"canvas-pixel-preview-100",           N_("Pixel ×1"),             SECTION,    N_("Enable pixel preview (×1)"), nullptr,
        [](auto desktop) { canvas_pixel_preview_cap(desktop, 1.0); }, get_canvas_pixel_preview_100,
        nullptr, nullptr, nullptr, N_("Pixel Preview: ×1")},
    {"canvas-pixel-preview-200",           N_("Pixel ×2"),             SECTION,    N_("Enable pixel preview (×2)"), nullptr,
        [](auto desktop) { canvas_pixel_preview_cap(desktop, 2.0); }, get_canvas_pixel_preview_200,
        nullptr, nullptr, nullptr, N_("Pixel Preview: ×2")},
    // clang-format on
});

void add_actions_canvas_pixel_preview(LineaApplication* app) {
    ActionRegistry::get().registerActions(app, canvas_pixel_entries, true);
}

void add_actions_canvas_mode(LineaApplication* app) {
    auto& registry = ActionRegistry::get();
    registry.registerActions(app, canvas_mode_entries);

    add_actions_canvas_pixel_preview(app);
}
