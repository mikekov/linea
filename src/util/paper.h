// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Inkscape Paper Sizes
 *
 * Authors:
 *
 * Copyright (C) 2013 AUTHORS
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include <string>
#include <vector>
#include <2geom/point.h>

#include "units.h"

#ifndef INKSCAPE_UTIL_PAPER_H
#define INKSCAPE_UTIL_PAPER_H

namespace Inkscape {

/**
 * Data class used to store common paper dimensions from pages.csv
 */
class PaperSize {
public:
    PaperSize();
    PaperSize(std::string name, double width, double height, const Inkscape::Util::Unit* unit);
    PaperSize(const PaperSize& other) { assign(other); }
    PaperSize& operator = (const PaperSize& other) {
        assign(other);
        return *this;
    }

    ~PaperSize() = default;

    std::string name;
    Geom::Point size;
    double width;
    double height;
    const Inkscape::Util::Unit* unit; /// pointer to object in UnitTable, do not delete

    std::string getDescription(bool landscape) const;
    static std::string toDimsString(double x, double y, const Util::Unit* unit);

    static const std::vector<PaperSize>& getPageSizes();
    static const PaperSize* findPaperSize(double width, double height, const Inkscape::Util::Unit* unit);

    static std::string toDescription(std::string name, double x, double y, const Inkscape::Util::Unit* unit);

private:
    void assign(const PaperSize& other);
    static std::string formatNumber(double val);
};

} // namespace Inkscape

#endif // define INKSCAPE_UTIL_UNITS_H
