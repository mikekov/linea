// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Linea::Debug::SysVHeap - malloc() statistics via System V interface
 *
 * Authors:
 *   MenTaLguY <mental@rydia.net>
 *
 * Copyright (C) 2005 MenTaLguY
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#ifndef SEEN_LINEA_DEBUG_SYSV_HEAP_H
#define SEEN_LINEA_DEBUG_SYSV_HEAP_H

#include "debug/heap.h"

namespace Linea {
namespace Debug {

class SysVHeap : public Heap {
public:
    SysVHeap() = default;

    int features() const override;

    const char* name() const override { return "standard malloc()"; }
    Stats stats() const override;
    void force_collect() override {}
};

} // namespace Debug
} // namespace Linea

#endif
