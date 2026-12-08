// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Unit tests for the HWB color space
 *
 * Copyright (C) 2026 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "spaces-testbase.h"

namespace {

using Space::Type::HWB;
using Space::Type::RGB;

// clang-format off
INSTANTIATE_TEST_SUITE_P(ColorsSpacesHwb, fromString, testing::Values(
    // Taken from the w3c hwb example chart
    _P(in, "hwb(0 20 20)",              { 0.0,   0.2,  0.2         }, 0xcc3333ff),
    _P(in, "hwb(30 20.0 20.0)",         { 0.083, 0.2,  0.2         }, 0xcc7f33ff),
    _P(in, "hwb(90 20 20)",             { 0.25,  0.2,  0.2         }, 0x80cc33ff),
    _P(in, "hwb(0 40 40)",              { 0.0,   0.4,  0.4         }, 0x996666ff),
    _P(in, "hwb(30deg 40 40)",          { 0.083, 0.4,  0.4         }, 0x997f66ff),
    _P(in, "hwb(0.25turn 40 40)",       { 0.25,  0.4,  0.4         }, 0x809966ff),
    _P(in, "hwb(0 60 60%)",             { 0.0,   0.6,  0.6         }, 0x808080ff),
    _P(in, "hwb(30 60% 60)",            { 0.083, 0.6,  0.6         }, 0x808080ff),
    _P(in, "   hwb(90 60 60)   ",       { 0.25,  0.6,  0.6         }, 0x808080ff),
    _P(in, "hwb(0 80 80)",              { 0.0,   0.8,  0.8         }, 0x808080ff),
    _P(in, "hwb(0 100 100 / 0.5)",      { 0.0,   1.0,  1.0,   0.5  }, 0x80808080)
));

INSTANTIATE_TEST_SUITE_P(ColorsSpacesHwb, badColorString, testing::Values(
    "hwb", "hwb(", "hwb(360,"
));

INSTANTIATE_TEST_SUITE_P(ColorsSpacesHwb, toString, testing::Values(
    _P(out, HWB, { 0.333, 0.64,   0.2         }, "hwb(119 64 20)"),
    _P(out, HWB, { 0.333, 0.0516, 0.742       }, "hwb(119 5.16 74.2)"),
    _P(out, HWB, { 1.0,   0.002,  0.996       }, "hwb(360 0.2 99.6)"),
    _P(out, HWB, { 0,     0,      0.8,   0.8  }, "hwb(0 0 80 / 80%)"),
    _P(out, HWB, { 0,     0,      0.8,   0.8  }, "hwb(0 0 80)", false)
));

INSTANTIATE_TEST_SUITE_P(ColorsSpacesHwb, convertColorSpace, testing::Values(
    // w3c hwb example chart converted to sRGB
    _P(inb, HWB, {0.000, 0.2, 0.2}, RGB, {0.8, 0.2, 0.2}),   // hwb(0 20 20)  = #cc3333
    _P(inb, HWB, {0.083, 0.2, 0.2}, RGB, {0.8, 0.5, 0.2}),   // hwb(30 20 20) = #cc7f33
    _P(inb, HWB, {0.250, 0.2, 0.2}, RGB, {0.5, 0.8, 0.2}),   // hwb(90 20 20) = #80cc33
    _P(inb, HWB, {0.000, 0.4, 0.4}, RGB, {0.6, 0.4, 0.4}),   // hwb(0 40 40)  = #996666
    _P(inb, HWB, {0.500, 0.0, 0.0}, RGB, {0.0, 1.0, 1.0}),   // pure cyan
    _P(inb, HWB, {0.500, 0.2, 0.2}, RGB, {0.2, 0.8, 0.8}),
    _P(inb, HWB, {0.000, 1.0, 0.0}, RGB, {1.0, 1.0, 1.0}),
    _P(inb, HWB, {0.000, 0.0, 1.0}, RGB, {0.0, 0.0, 0.0}),

    // Whiteness + blackness above 1.0 collapse to a shade of gray per the
    // hwb definition, so these cannot round-trip back to the same values
    _P(inb, HWB, {0.000, 0.6, 0.6}, RGB, {0.5, 0.5, 0.5}, false),
    _P(inb, HWB, {0.250, 1.0, 0.0}, RGB, {1.0, 1.0, 1.0}, false),

    // No conversion
    _P(inb, HWB, {1.000, 0.4, 0.2}, HWB, {1.000, 0.4, 0.2})
));

INSTANTIATE_TEST_SUITE_P(ColorsSpacesHwb, normalize, testing::Values(
    // Note HWB is special in that it's hue component is radial so -0.2 == +0.8
    _P(inb, HWB, { 0.5,   0.5,   0.5,   0.5  }, HWB, { 0.5,   0.5,   0.5,   0.5  }),
    _P(inb, HWB, { 1.2,   1.2,   1.2,   1.2  }, HWB, { 0.2,   1.0,   1.0,   1.0  }),
    _P(inb, HWB, {-0.2,  -0.2,  -0.2,  -0.2  }, HWB, { 0.8,   0.0,   0.0,   0.0  }),
    _P(inb, HWB, { 0.0,   0.0,   0.0,   0.0  }, HWB, { 0.0,   0.0,   0.0,   0.0  }),
    _P(inb, HWB, { 1.0,   1.0,   1.0,   1.0  }, HWB, { 1.0,   1.0,   1.0,   1.0  })
));
// clang-format on

TEST(ColorsSpacesHwb, components)
{
    auto c = Manager::get().find(HWB)->getComponents();
    ASSERT_EQ(c.size(), 3);
    ASSERT_EQ(c[0].id, "h");
    ASSERT_EQ(c[1].id, "w");
    ASSERT_EQ(c[2].id, "b");
    ASSERT_EQ(c[0].index, 0);
    ASSERT_EQ(c[1].index, 1);
    ASSERT_EQ(c[2].index, 2);
}

} // namespace

/*
  Local Variables:
  mode:c++
  c-file-style:"stroustrup"
  c-file-offsets:((innamespace . 0)(inline-open . 0))
  indent-tabs-mode:nil
  fill-column:99
  End:
*/
// vim: expandtab:shiftwidth=4:tabstop=8:softtabstop=4 :
