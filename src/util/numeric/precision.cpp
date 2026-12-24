// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Stringstream internal linking
 *
 * Copyright (C) 2026 AUTHORS
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "precision.h"

#include "preferences.h"

// WARNING: Do not include this file in Unit Testing! Use the mock file instead.

namespace Linea::Util {

int get_default_numeric_precision() {
    Linea::Preferences* prefs = Linea::Preferences::get();
    return prefs->getInt("/options/svgoutput/numericprecision", 10);
}

int get_opacity_default_precision() {
    Linea::Preferences* prefs = Linea::Preferences::get();
    return prefs->getInt("/options/svgoutput/opacity-precision", 3);
}

} // namespace Linea::Util
