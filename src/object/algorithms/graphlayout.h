// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * graph layout functions.
 */
/*
 * Authors:
 *   Tim Dwyer <tgdwyer@gmail.com>
 *
 * Copyright (C) 2005 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef SEEN_GRAPHLAYOUT_H
#define SEEN_GRAPHLAYOUT_H

#include <list>
#include <vector>

class SPItem;

void graphlayout(const std::vector<SPItem*>& items);

bool isConnector(const SPItem* const item);

void filterConnectors(const std::vector<SPItem*>& items, std::list<SPItem*>& filtered);

#endif // SEEN_GRAPHLAYOUT_H
