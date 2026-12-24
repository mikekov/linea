// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * Tests for Linea::Util::NullableString
 *//*
 * Copyright (C) 2026 Linea contributors
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "util/nullable-string.h"

#include <gtest/gtest.h>

using Linea::Util::NullableString;

TEST(NullableStringTest, Construction) {
    EXPECT_FALSE(NullableString{}.has_value());
    EXPECT_FALSE(NullableString{nullptr}.has_value());
    EXPECT_TRUE(NullableString{""}.has_value());
    EXPECT_TRUE(NullableString{"x"}.has_value());
}

TEST(NullableStringTest, BoolConversion) {
    EXPECT_FALSE(static_cast<bool>(NullableString{}));
    EXPECT_TRUE(static_cast<bool>(NullableString{""}));
    EXPECT_TRUE(static_cast<bool>(NullableString{"x"}));
}

TEST(NullableStringTest, Missing) {
    EXPECT_TRUE(NullableString{}.missing());
    EXPECT_TRUE(NullableString{nullptr}.missing());
    EXPECT_FALSE(NullableString{""}.missing());   // present-but-empty is not missing
    EXPECT_FALSE(NullableString{"x"}.missing());
}

TEST(NullableStringTest, HasContent) {
    EXPECT_FALSE(NullableString{}.has_content());
    EXPECT_FALSE(NullableString{""}.has_content());
    EXPECT_TRUE(NullableString{"x"}.has_content());
}

TEST(NullableStringTest, Accessors) {
    NullableString absent, empty{""}, value{"abc"};

    EXPECT_EQ(absent.data(), nullptr);
    EXPECT_EQ(empty.data(), std::string_view(""));
    EXPECT_STREQ(value.data(), "abc");

    EXPECT_STREQ(absent.c_str(), "");
    EXPECT_STREQ(empty.c_str(), "");
    EXPECT_STREQ(value.c_str(), "abc");

    EXPECT_STREQ(absent.value_or("fallback"), "fallback");
    EXPECT_STREQ(empty.value_or("fallback"), "");
    EXPECT_STREQ(value.value_or("fallback"), "abc");

    EXPECT_EQ(absent.value(), std::string_view());
    EXPECT_EQ(empty.value(), std::string_view(""));
    EXPECT_EQ(value.value(), std::string_view("abc"));

    EXPECT_EQ(absent.str(), "");
    EXPECT_EQ(value.str(), "abc");
}

TEST(NullableStringTest, CompareWithNullableString) {
    NullableString a, b{"x"}, c{"x"}, empty{""};

    EXPECT_TRUE(a == a);
    EXPECT_TRUE(b == c);
    EXPECT_FALSE(a == b);
    EXPECT_TRUE(a != b);
    EXPECT_FALSE(a == empty);   // absent != empty string
    EXPECT_TRUE(b != empty);

    EXPECT_TRUE(a < b);         // absent orders before everything
    EXPECT_TRUE(a < empty);
    EXPECT_TRUE(empty < b);
    EXPECT_TRUE(b > a);
    EXPECT_TRUE(b <= c && b >= c);
}

TEST(NullableStringTest, CompareWithCharPtr) {
    NullableString a, b{"x"}, empty{""};
    const char* x = "x";
    const char* null = nullptr;

    EXPECT_TRUE(b == x);
    EXPECT_TRUE(x == b);
    EXPECT_TRUE(b == "x");
    EXPECT_TRUE("x" == b);
    EXPECT_FALSE(a == x);
    EXPECT_FALSE(x == a);
    EXPECT_TRUE(a != "x");
    EXPECT_TRUE("x" != a);
    EXPECT_FALSE(empty == "x");
    EXPECT_TRUE(empty == "");

    EXPECT_TRUE(a == null);     // absent == null char*
    EXPECT_TRUE(null == a);
    EXPECT_FALSE(b == null);

    EXPECT_TRUE(a < "x");
    EXPECT_TRUE("x" > a);
    EXPECT_TRUE(empty < x);
    EXPECT_TRUE(b <= x && b >= x);
}

TEST(NullableStringTest, CompareWithNullptr) {
    NullableString a, b{"x"}, empty{""};

    EXPECT_TRUE(a == nullptr);
    EXPECT_TRUE(nullptr == a);
    EXPECT_FALSE(b == nullptr);
    EXPECT_FALSE(nullptr == b);
    EXPECT_FALSE(empty == nullptr);
    EXPECT_TRUE(b != nullptr);
    EXPECT_TRUE(nullptr != empty);

    EXPECT_TRUE(a <= nullptr);
    EXPECT_TRUE(b > nullptr);
    EXPECT_TRUE(nullptr < b);
}

TEST(NullableStringTest, CompareWithStringView) {
    NullableString a, b{"x"}, empty{""};
    std::string_view x = "x", e;

    EXPECT_TRUE(b == x);
    EXPECT_TRUE(x == b);
    EXPECT_FALSE(a == x);       // absent is never equal, even to empty
    EXPECT_FALSE(a == e);
    EXPECT_TRUE(a != e);
    EXPECT_TRUE(empty == e);    // present-but-empty == empty view

    EXPECT_TRUE(a < x);
    EXPECT_TRUE(a < e);
    EXPECT_TRUE(x > a);
    EXPECT_TRUE(b <= x && b >= x);
}

TEST(NullableStringTest, CompareWithStdString) {
    NullableString a, b{"x"}, empty{""};
    std::string x = "x", e;

    EXPECT_TRUE(b == x);
    EXPECT_TRUE(x == b);
    EXPECT_TRUE(x != a);
    EXPECT_FALSE(a == e);
    EXPECT_TRUE(empty == e);

    EXPECT_TRUE(a < x);
    EXPECT_TRUE(x > a);
    EXPECT_TRUE(b <= x && b >= x);
}

TEST(NullableStringTest, CompareWithUstring) {
    NullableString a, b{"x"}, empty{""};
    Glib::ustring x = "x", e;

    EXPECT_TRUE(b == x);
    EXPECT_TRUE(x == b);
    EXPECT_TRUE(x != a);
    EXPECT_FALSE(a == e);
    EXPECT_TRUE(empty == e);

    EXPECT_TRUE(a < x);
    EXPECT_TRUE(x > a);
    EXPECT_TRUE(b <= x && b >= x);
}

TEST(NullableStringTest, ConstCharPtrInterop) {
    NullableString a;
    Inkscape::Util::const_char_ptr ccp{"x"};
    NullableString from_ccp{ccp};
    EXPECT_TRUE(from_ccp == "x");
    EXPECT_TRUE(a == NullableString{Inkscape::Util::const_char_ptr{}});
}
