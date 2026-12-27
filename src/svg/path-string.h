// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * Linea::SVG::PathString - builder for SVG path strings
 *//*
 * Authors: see git history
 * 
 * Copyright 2007 MenTaLguY <mental@rydia.net>
 * Copyright 2008 Jasper van de Gronde <th.v.d.gronde@hccnet.nl>
 * Copyright 2013 Tavmjong Bah <tavmjong@free.fr>
 * Copyright (C) 2014 Authors
 * 
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef SEEN_LINEA_SVG_PATH_STRING_H
#define SEEN_LINEA_SVG_PATH_STRING_H

#include <cstdio>
#include <string>
#include <glibmm/ustring.h>
#include <2geom/point.h>

namespace Linea {

namespace SVG {

// Relative vs. absolute coordinates
enum PATHSTRING_FORMAT {
    PATHSTRING_ABSOLUTE, // Use only absolute coordinates
    PATHSTRING_RELATIVE, // Use only relative coordinates
    PATHSTRING_OPTIMIZE, // Optimize for path string length
    PATHSTRING_FORMAT_SIZE
};

/**
 * Builder for SVG path strings.
 */
class PathString {
public:
    PathString();
    PathString(PATHSTRING_FORMAT format, int precision, int minexp, bool force);

    // Override the preference-loaded format, e.g. to emit cheap absolute
    // coordinates for internally generated paths.
    void setFormat(PATHSTRING_FORMAT format) { _format = format; }

    // default copy
    // default assign

    const std::string& string() {
        const std::string& t = tail();
        final.reserve(commonbase.size() + t.size());
        final = commonbase;
        final += tail();
        // std::cout << " final: " << final << std::endl;
        return final;
    }

    operator const std::string&() { return string(); }

    operator const Glib::ustring() const { return commonbase + tail(); }

    const char* c_str() { return string().c_str(); }

    PathString& moveTo(Geom::Coord x, Geom::Coord y) { return moveTo(Geom::Point(x, y)); }

    PathString& moveTo(Geom::Point p) {
        _appendOp('M', 'm');
        _appendPoint(p, true);
        _rel_state.setInitialPoint();
        _abs_state.setInitialPoint();

        return *this;
    }

    PathString& lineTo(Geom::Coord x, Geom::Coord y) { return lineTo(Geom::Point(x, y)); }

    PathString& lineTo(Geom::Point p) {
        _appendOp('L', 'l');
        _appendPoint(p, true);
        return *this;
    }

    PathString& horizontalLineTo(Geom::Coord x) {
        _appendOp('H', 'h');
        _appendX(x, true);
        return *this;
    }

    PathString& verticalLineTo(Geom::Coord y) {
        _appendOp('V', 'v');
        _appendY(y, true);
        return *this;
    }

    PathString& quadTo(Geom::Coord cx, Geom::Coord cy, Geom::Coord x, Geom::Coord y) {
        return quadTo(Geom::Point(cx, cy), Geom::Point(x, y));
    }

    PathString& quadTo(Geom::Point c, Geom::Point p) {
        _appendOp('Q', 'q');
        _appendPoint(c, false);
        _appendPoint(p, true);
        return *this;
    }

    PathString& curveTo(Geom::Coord x0, Geom::Coord y0, Geom::Coord x1, Geom::Coord y1, Geom::Coord x, Geom::Coord y) {
        return curveTo(Geom::Point(x0, y0), Geom::Point(x1, y1), Geom::Point(x, y));
    }

    PathString& curveTo(Geom::Point c0, Geom::Point c1, Geom::Point p) {
        _appendOp('C', 'c');
        _appendPoint(c0, false);
        _appendPoint(c1, false);
        _appendPoint(p, true);
        return *this;
    }

    /**
     *  \param rot the angle in degrees
     */
    PathString& arcTo(Geom::Coord rx, Geom::Coord ry, Geom::Coord rot, bool large_arc, bool sweep, Geom::Point p) {
        _appendOp('A', 'a');
        _appendValue(Geom::Point(rx, ry));
        _appendValue(rot);
        _appendFlag(large_arc);
        _appendFlag(sweep);
        _appendPoint(p, true);
        return *this;
    }

    PathString& closePath() {
        _abs_state.appendOp('Z');
        _abs_state.closePath();
        if (_format != PATHSTRING_ABSOLUTE) {
            _rel_state.appendOp('z');
            _rel_state.closePath();
        }

        return *this;
    }

private:
    void _appendOp(char abs_op, char rel_op);

    // The relative state's output is only used by PATHSTRING_RELATIVE and
    // PATHSTRING_OPTIMIZE; in PATHSTRING_ABSOLUTE mode every relative append
    // (a log10/pow computation per coordinate) is dead work, and so is the
    // rounded-value read-back that feeds it.
    void _appendFlag(bool flag) {
        _abs_state.append(flag);
        if (_format != PATHSTRING_ABSOLUTE) _rel_state.append(flag);
    }

    void _appendValue(Geom::Coord v) {
        _abs_state.append(v);
        if (_format != PATHSTRING_ABSOLUTE) _rel_state.append(v);
    }

    void _appendValue(Geom::Point p) {
        _abs_state.append(p);
        if (_format != PATHSTRING_ABSOLUTE) _rel_state.append(p);
    }

    void _appendX(Geom::Coord x, bool sc) {
        if (_format == PATHSTRING_ABSOLUTE) {
            _abs_state.append(x);
            return;
        }
        double rx;
        _abs_state.append(x, rx, Geom::X, sc);
        _rel_state.appendRelative(rx, Geom::X, sc);
    }

    void _appendY(Geom::Coord y, bool sc) {
        if (_format == PATHSTRING_ABSOLUTE) {
            _abs_state.append(y);
            return;
        }
        double ry;
        _abs_state.append(y, ry, Geom::Y, sc);
        _rel_state.appendRelative(ry, Geom::Y, sc);
    }

    void _appendPoint(Geom::Point p, bool sc) {
        if (_format == PATHSTRING_ABSOLUTE) {
            _abs_state.append(p);
            return;
        }
        Geom::Point rp;
        _abs_state.append(p, rp, sc);
        _rel_state.appendRelative(rp, sc);
    }

    struct State {
        State(int precision = 8, int minexp = -8) {
            _precision = precision;
            _minexp = minexp;
        }

        void appendOp(char op) {
            if (prevop != 0) str += ' ';
            str += op;
            prevop = (op == 'M' ? 'L' : op == 'm' ? 'l' : op);
        }

        void append(bool flag) {
            str += ' ';
            str += (flag ? '1' : '0');
        }

        void append(Geom::Coord v);
        void append(Geom::Point v);
        void append(Geom::Coord v, Geom::Coord& rv, Geom::Dim2 dim, bool set_current);
        void append(Geom::Point p, Geom::Point& rp, bool set_current);
        void appendRelative(Geom::Coord v, Geom::Dim2 d, bool set_current);
        void appendRelative(Geom::Point p, bool set_current);
        void closePath();
        void setInitialPoint();

        bool operator <= (const State& s) const {
            if (str.size() < s.str.size()) return true;
            if (str.size() > s.str.size()) return false;
            if (switches < s.switches) return true;
            if (switches > s.switches) return false;
            return true;
        }

        // Note: changing this to Glib::ustring might cause problems in path-string.cpp because it assumes that
        //       size() returns the size of the string in BYTES (and Glib::ustring::resize is terribly slow)
        std::string str;
        unsigned int switches = 0;
        char prevop = 0;
        int _minexp;
        int _precision;

    private:
        void appendNumber(double v, int precision, int minexp);
        void appendNumber(double v, double& rv);
        void appendNumber(double v, int precision, int minexp, double& result_out);
        void appendRelativeCoord(Geom::Coord v, Geom::Dim2 dim, bool set_current);

        Geom::Point current_pos;
        Geom::Point initial_point;
    } _abs_state, _rel_state; // State with the last operator being an absolute/relative operator

    // If both states have a common prefix it is stored here.
    // Separating out the common prefix prevents repeated copying between the states
    // to cause a quadratic time complexity (in the number of characters/operators)
    std::string commonbase;
    std::string final;
    const std::string& tail() const {
        return ((_format == PATHSTRING_ABSOLUTE) || (_format == PATHSTRING_OPTIMIZE && _abs_state <= _rel_state)
                    ? _abs_state.str
                    : _rel_state.str);
    }

    PATHSTRING_FORMAT _format;
    bool _force_repeat_commands;
};

} // namespace SVG

} // namespace Linea

#endif
