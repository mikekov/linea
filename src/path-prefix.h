// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * TODO: insert short description here
 *//*
 * Authors: see git history
 *
 * Copyright (C) 2018 Authors
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef SEEN_PATH_PREFIX_H
#define SEEN_PATH_PREFIX_H

#include <string>

const char* get_inkscape_datadir();
const char* get_program_name();
const char* get_program_dir();
const char* get_user_config_dir();

void set_xdg_env();

#endif /* _PATH_PREFIX_H_ */
