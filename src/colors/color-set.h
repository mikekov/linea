// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * A set of colors which can be modified together used for color pickers
 *//*
 * Copyright (C) 2024 Authors
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */
#ifndef SEEN_COLORS_COLOR_SET
#define SEEN_COLORS_COLOR_SET

#include <memory>
#include <optional>
#include <vector>
#include <sigc++/scoped_connection.h>
#include <sigc++/signal.h>

#include "colors/color.h"

namespace Inkscape::Colors {
class Color;
namespace Space {
class AnySpace;
class Components;
class Component;
} // namespace Space

using IdColors = std::vector<std::pair<std::string, Color>>;

class ColorSet {
public:
    ColorSet(std::shared_ptr<Space::AnySpace> space = {}, std::optional<bool> alpha = {});

    // By default, disallow copy constructor
    ColorSet(const ColorSet& obj) = delete;

    IdColors::const_iterator begin() const { return std::begin(_colors); }
    IdColors::const_iterator end() const { return std::end(_colors); }
    IdColors::iterator begin() { return std::begin(_colors); }
    IdColors::iterator end() { return std::end(_colors); }

    // Signals allow the set to be tied into various interfaces
    bool isBlocked() const { return _blocked; }
    bool isGrabbed() const { return _grabbed; }

    sigc::signal<void()> signal_grabbed;
    sigc::signal<void()> signal_released;
    sigc::signal<void()> signal_changed;
    sigc::signal<void()> signal_cleared;

    void grab();
    void release();
    void block() { _blocked = true; }
    void unblock() { _blocked = false; }

    // Information about the color set's meta data
    const Space::Components& getComponents() const;
    const std::shared_ptr<Space::AnySpace> getSpaceConstraint() const { return _space_constraint; }
    const std::optional<bool> getAlphaConstraint() const { return _alpha_constraint; }

    // Set and get a single color (i.e. not a list of colors)
    bool set(const Color& color);
    std::optional<Color> get() const;
    void clear();

    // Control the list of colors by id
    std::optional<Color> get(const std::string& id) const;
    bool set(std::string id, const Color& color);

    // Change the colors in some way and send signals
    unsigned setAll(const ColorSet& other);
    unsigned setAll(const Color& other);
    unsigned setAll(const Space::Component& c, double value);
    std::vector<double> getAll(const Space::Component& c) const;

    // Set and get specific color components
    void setAverage(const Space::Component& c, double value);
    double getAverage(const Space::Component& c) const;
    Color getAverage() const;

    // Ask for information about the whole set of colors
    unsigned size() const;

    bool isEmpty() const { return _colors.empty(); }
    bool isSame() const;
    std::shared_ptr<Space::AnySpace> getBestSpace() const;

    bool isValid(const Space::Component& component) const;

private:
    bool _set(const std::string& id, const Color& color);
    void colors_changed();
    void colors_cleared();

    IdColors _colors;

    // Utility container for very fast id lookup
    std::unordered_map<std::string, size_t> _colors_index;

    // Constraints can only be set up at construction so are immutable.
    const std::shared_ptr<Space::AnySpace> _space_constraint;
    const std::optional<bool> _alpha_constraint;

    // States which are set during the lifetime of the set
    bool _grabbed = false;
    bool _blocked = false;
};

} // namespace Inkscape::Colors

#endif
