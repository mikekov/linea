// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Linea integration test main.
 *
 * Copyright (C) 2015 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include <gtest/gtest.h>

#include <QApplication>

#include <glib.h>
#include <giomm/init.h>
#include <gsl/gsl_errno.h>

#include "inkgc/gc-core.h"
#include "util/statics.h"

int main(int argc, char** argv) {
    // The ported code uses Qt objects (timers, dispatchers) which require a
    // running Qt event loop; widget-less tests run on the offscreen platform.
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QApplication app(argc, argv);

    Inkscape::Util::Statics statics;

    // Opt into handling GSL errors locally, rather than crashing.
    gsl_set_error_handler_off();

    // If possible, unit tests shouldn't require a GUI session
    // since this won't generally be available in auto-builders

    Gio::init();

    Inkscape::GC::init();

    ::testing::InitGoogleTest(&argc, argv);
    auto ret = RUN_ALL_TESTS();

    return ret;
}
