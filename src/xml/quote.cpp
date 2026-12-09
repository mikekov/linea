// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * @brief XML quoting routines
 *//*
 * Authors:
 * see git history
 *   Krzysztof Kosiński <tweenk.pl@gmail.com>
 *
 * Copyright (C) 2015 Authors
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "xml/quote.h"

#include <cstring>
#include <glib.h>

/// Returns the length of the string after quoting the characters <code>"&amp;&lt;&gt;</code>.
size_t xml_quoted_strlen(const char* val) {
    if (!val) return 0;
    size_t len = 0;

    for (const char* valp = val; *valp; ++valp) {
        switch (*valp) {
            case '"':
                len += 6; // &quot;
                break;
            case '&':
                len += 5; // &amp;
                break;
            case '<':
            case '>':
                len += 4; // &lt; or &gt;
                break;
            default:
                ++len;
                break;
        }
    }
    return len;
}

char* xml_quote_strdup(const char* src) {
    size_t len = xml_quoted_strlen(src);
    char* result = static_cast<char*>(g_malloc(len + 1));
    char* resp = result;

    for (const char* srcp = src; *srcp; ++srcp) {
        switch (*srcp) {
            case '"':
                strcpy(resp, "&quot;");
                resp += 6;
                break;
            case '&':
                strcpy(resp, "&amp;");
                resp += 5;
                break;
            case '<':
                strcpy(resp, "&lt;");
                resp += 4;
                break;
            case '>':
                strcpy(resp, "&gt;");
                resp += 4;
                break;
            default:
                *resp++ = *srcp;
                break;
        }
    }
    *resp = 0;
    return result;
}

// quote: ", &, <, >
