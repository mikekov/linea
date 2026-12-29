// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Authors:
 *   Vaibhav Malik <vaibhavmalik2018@gmail.com>
 *
 * The contents of this file may be used under the GNU General Public License Version 2 or later.
 *
 */

#include "svg-path-parser.h"

#include <unordered_map>
#include <boost/spirit/home/x3.hpp>

namespace Linea {

/** @brief Reformat a path 'd' attibute for better readability. */
std::string SvgPathParser::prettify_svgd(const std::string& d) {
    if (d.empty()) {
        return {};
    }

    // Reserve 25% extra space to avoid reallocations
    std::string out;
    out.reserve(d.size() * 5 / 4);

    int args_needed = 0;
    int args_seen = 0;
    bool first_line = true;

    // Actions to perform on encountering a path command
    auto on_command = [&](char cmd) {
        if (!first_line) {
            out.push_back('\n');
        }

        first_line = false;
        args_needed = get_command_arg_count(cmd);
        args_seen = 0;
        out.push_back(cmd);

        if (args_needed != 0) {
            out.push_back(' ');
        }
    };

    // Actions to perform on encountering a number (floating or integer)
    auto on_number = [&](const std::string& num) {
        if (args_seen > 0) {
            if (args_seen == args_needed) {
                out.append("\n  ");
                args_seen = 0;
            } else {
                out.push_back(' ');
            }
        }
        out.append(num);
        ++args_seen;
    };

    scan_svgd(d, on_command, on_number, [](const std::string&) {});

    return out;
}

void SvgPathParser::scan_svgd(const std::string& d,
                              const std::function<void(char)>& on_command,
                              const std::function<void(const std::string&)>& on_number,
                              const std::function<void(const std::string&)>& on_separator) {
    namespace x3 = boost::spirit::x3;

    const auto command = x3::char_("A-Za-z")[([&](auto& ctx) { on_command(x3::_attr(ctx)); })];

    const auto number = x3::raw[x3::double_][([&](auto& ctx) {
        on_number(std::string(x3::_attr(ctx).begin(), x3::_attr(ctx).end()));
    })];

    const auto separator = x3::raw[+x3::char_(" \t\r\n,")][([&](auto& ctx) {
        on_separator(std::string(x3::_attr(ctx).begin(), x3::_attr(ctx).end()));
    })];

    // Any other stray character is reported like a separator, so every byte
    // of the input reaches a callback and nothing is silently dropped.
    const auto stray = x3::raw[x3::char_][([&](auto& ctx) {
        on_separator(std::string(x3::_attr(ctx).begin(), x3::_attr(ctx).end()));
    })];

    const auto grammar = *(command | number | separator | stray);
    x3::parse(d.begin(), d.end(), grammar);
}

int SvgPathParser::get_command_arg_count(char cmd) {
    static const std::unordered_map<char, int> cmd_argument_count_map{
        {'Z', 0}, {'z', 0}, {'H', 1}, {'h', 1}, {'V', 1}, {'v', 1}, {'M', 2}, {'m', 2}, {'L', 2}, {'l', 2},
        {'T', 2}, {'t', 2}, {'Q', 4}, {'q', 4}, {'S', 4}, {'s', 4}, {'C', 6}, {'c', 6}, {'A', 7}, {'a', 7}};

    auto it = cmd_argument_count_map.find(cmd);
    return it != cmd_argument_count_map.end() ? it->second : 0;
}

} // Namespace Inkscape
