// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Copyright (C) 2023 AUTHORS
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */
#ifndef SEEN_COLORS_UTILS_H
#define SEEN_COLORS_UTILS_H

#include <algorithm>
#include <cassert>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "channels.h"

/* Useful composition macros */

constexpr double SP_COLOR_U_TO_F(uint32_t v) {
    return v / 255.0;
}
constexpr uint32_t SP_COLOR_F_TO_U(double v) {
    return (unsigned int)(std::clamp(v, 0.0, 1.0) * 255. + .5);
}
constexpr uint32_t SP_RGBA32_R_U(uint32_t v) {
    return (v >> 24) & 0xff;
}
constexpr uint32_t SP_RGBA32_G_U(uint32_t v) {
    return (v >> 16) & 0xff;
}
constexpr uint32_t SP_RGBA32_B_U(uint32_t v) {
    return (v >> 8) & 0xff;
}
constexpr uint32_t SP_RGBA32_A_U(uint32_t v) {
    return v & 0xff;
}
constexpr double SP_RGBA32_R_F(uint32_t v) {
    return SP_COLOR_U_TO_F(SP_RGBA32_R_U(v));
}
constexpr double SP_RGBA32_G_F(uint32_t v) {
    return SP_COLOR_U_TO_F(SP_RGBA32_G_U(v));
}
constexpr double SP_RGBA32_B_F(uint32_t v) {
    return SP_COLOR_U_TO_F(SP_RGBA32_B_U(v));
}
constexpr double SP_RGBA32_A_F(uint32_t v) {
    return SP_COLOR_U_TO_F(SP_RGBA32_A_U(v));
}

constexpr uint32_t SP_RGBA32_U_COMPOSE(uint32_t r, uint32_t g, uint32_t b, uint32_t a) {
    return ((r & 0xff) << 24) | ((g & 0xff) << 16) | ((b & 0xff) << 8) | (a & 0xff);
}
constexpr uint32_t SP_RGBA32_F_COMPOSE(double r, double g, double b, double a) {
    return SP_RGBA32_U_COMPOSE(SP_COLOR_F_TO_U(r), SP_COLOR_F_TO_U(g), SP_COLOR_F_TO_U(b), SP_COLOR_F_TO_U(a));
}
constexpr uint32_t SP_RGBA32_C_COMPOSE(uint32_t c, double o) {
    return SP_RGBA32_U_COMPOSE(SP_RGBA32_R_U(c), SP_RGBA32_G_U(c), SP_RGBA32_B_U(c), SP_COLOR_F_TO_U(o));
}

constexpr uint32_t compose_argb32(double a, double r, double g, double b) {
    return SP_RGBA32_U_COMPOSE(SP_COLOR_F_TO_U(a), SP_COLOR_F_TO_U(r), SP_COLOR_F_TO_U(g), SP_COLOR_F_TO_U(b));
}

/**
 * One of possible rgb to grayscale formulas. This one is called "luminance",
 * "luminosity" or "luma". Returns a 16-bit value, 0x8000 is mid-grey.
 */
constexpr uint16_t get_luminance(uint32_t r, uint32_t g, uint32_t b) {
    return ((1063 * r + 3576 * g + 361 * b) * 257 + 2500) / 5000;
}

static_assert(
    [] {
        for (int x = 0; x < 256; x++) {
            const uint16_t hex = 0x101 * x;
            assert(get_luminance(x, x, x) == hex);
        }
        return true;
    }(),
    "get_luminance function doesn't produce expected luminance values");

/**
 * A set of useful color modifying functions which do not fit as generic
 * methods on the color class itself but which are used in various places.
 */
namespace Inkscape::Colors {

class Color;

uint32_t hex_to_rgba(const std::string& value);
ChannelValues rgba_to_values(uint32_t rgba, bool opacity);
std::string rgba_to_hex(uint32_t value, bool alpha = false);
std::string color_to_id(const std::optional<Color>& color);
std::string desc_to_id(const std::string& desc);

Color make_contrasted_color(const Color& orig, double amount);
Color make_theme_color(const Color& orig, bool dark);
Color make_disabled_color(const Color& orig, bool dark);

double perceptual_lightness(double l);
double get_perceptual_lightness(const Color& color);
std::pair<double, double> get_contrasting_color(double l);

/// Premultiply a vector of colour channels, assuming alpha is last.
constexpr void premultiply(std::span<double> vec) {
    const auto alpha = vec.back();
    for (int i = 0; i < vec.size() - 1; i++) {
        vec[i] *= alpha;
    }
}
inline ChannelValues premultiplied(std::span<const double> vec) {
    ChannelValues out{vec.begin(), vec.end()};
    premultiply(out);
    return out;
}

/// Unpremultiply a vector of colour channels, assuming alpha is last.
constexpr void unpremultiply(std::span<double> vec) {
    const auto alpha = vec.back();
    if (alpha == 0) {
        return;
    }
    for (int i = 0; i < vec.size() - 1; i++) {
        vec[i] /= alpha;
    }
}
inline ChannelValues unpremultiplied(std::span<const double> vec) {
    ChannelValues out{vec.begin(), vec.end()};
    unpremultiply(out);
    return out;
}

} // namespace Inkscape::Colors

#endif // SEEN_COLORS_UTILS_H
