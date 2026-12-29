// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Authors:
 *   Vaibhav Malik <vaibhavmalik2018@gmail.com>
 *
 * The contents of this file may be used under the GNU General Public License Version 2 or later.
 *
 */

#ifndef INK_SVG_PATH_FORMATTER_H
#define INK_SVG_PATH_FORMATTER_H

#include <functional>
#include <string>

namespace Linea {
class SvgPathParser {
public:
    static std::string prettify_svgd(const std::string& d);

    /** @brief Scan a path "d" string and report each token with its raw text.
     *
     * Every byte of the input is reported exactly once, in order: command
     * letters via on_command, number tokens via on_number, and everything
     * between them (separators, stray characters) via on_separator. This lets
     * callers rewrite parts of the text while preserving the original
     * formatting of everything else.
     */
    static void scan_svgd(const std::string& d,
                          const std::function<void(char)>& on_command,
                          const std::function<void(const std::string&)>& on_number,
                          const std::function<void(const std::string&)>& on_separator);

    // Returns the number of arguments a path command expects
    static int get_command_arg_count(char cmd);
};

} // Namespace Inkscape

#endif // INK_SVG_PATH_FORMATTER_H
