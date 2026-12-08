// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef SLOTRESOLVER_H
#define SLOTRESOLVER_H
/*
 * Author: PBS <pbs3141@gmail.com>
 * Copyright (C) 2022 Authors
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include <optional>
#include <string>
#include <unordered_map>

class SlotResolver final {
public:
    int read(const std::optional<std::string>& name) const;
    int read(const std::string& name) const;
    int write(const std::optional<std::string>& name);
    int write(const std::string& name);

private:
    std::unordered_map<std::string, int> map;
    int next = 1;
};

#endif // SLOTRESOLVER_H
