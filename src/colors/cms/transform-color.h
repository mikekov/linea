// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Authors: see git history
 *
 * Copyright (C) 2024-2025 Authors
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */
#ifndef SEEN_COLORS_CMS_TRANSFORM_COLOR_H
#define SEEN_COLORS_CMS_TRANSFORM_COLOR_H

#include <memory>
#include <span>
#include <vector>

#include "colors/channels.h"
#include "colors/spaces/enum.h"
#include "transform.h"

namespace Inkscape::Colors::CMS {

class Profile;
class TransformColor : public Transform {
public:
    TransformColor(const std::shared_ptr<Profile>& from, const std::shared_ptr<Profile>& to, RenderingIntent intent);

    bool do_transform(ChannelVector& io) const;

    template <typename In, typename Out>
    bool do_transform(const In& i, Out& o) {
        assert(i.size() >= _channels_in && o.size() >= _channels_out);
        cmsDoTransform(_handle, &i.front(), &o.front(), 1);
        return true;
    }

private:
    int _channels_in;
    int _channels_out;
};

class GamutChecker : public Transform {
public:
    GamutChecker(const std::shared_ptr<Profile>& from, const std::shared_ptr<Profile>& to);
    bool check_gamut(std::span<const double> input) const;
};

} // namespace Inkscape::Colors::CMS

#endif // SEEN_COLORS_CMS_TRANSFORM_COLOR_H
