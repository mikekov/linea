// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * Channels — inline-friendly storage for a color's channel values.
 */

#ifndef LINEA_COLORS_CHANNELS_H
#define LINEA_COLORS_CHANNELS_H

#include <boost/container/small_vector.hpp>

namespace Inkscape::Colors {

/**
 * Writable channel-buffer reference type: binds a
 * boost::container::small_vector<double, N> of any inline capacity. Use it
 * for reference parameters that read, append to or resize channel values.
 */
using ChannelVector = boost::container::small_vector_base<double>;

/**
 * Concrete channel storage. The inline capacity covers every fixed color
 * space + alpha (except CMYK, which needs up to 4 channels); larger ICC deviceN
 * profiles spill to the heap.
 */
using ChannelValues = boost::container::small_vector<double, 4>;

} // namespace Inkscape::Colors

#endif // LINEA_COLORS_CHANNELS_H
