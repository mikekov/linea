// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file filter-grain-test.cpp
 * Tests for the feTurbulence-based grain filter helpers.
 */

#include <gtest/gtest.h>

#include <algorithm>
#include <memory>
#include <string_view>

#include "document.h"
#include "object/sp-filter.h"
#include "object/sp-item.h"
#include "util/cast.h"
#include "util/filter-grain.h"
#include "xml/repr.h"

using namespace std::literals;

namespace {

constexpr auto GRAIN_DOC = R"svg(<?xml version="1.0" encoding="UTF-8"?>
<svg xmlns="http://www.w3.org/2000/svg" width="100" height="100">
  <defs>
    <filter id="grain">
      <feTurbulence type="fractalNoise" baseFrequency="0.7" numOctaves="3" seed="11" result="noise"/>
      <feColorMatrix in="noise" type="matrix" values="0.33 0.33 0.33 0 0 0.33 0.33 0.33 0 0 0.33 0.33 0.33 0 0 0 0 0 0 1" result="gray"/>
      <feBlend in="SourceGraphic" in2="gray" mode="overlay" result="blend"/>
      <feComposite in="blend" in2="SourceGraphic" operator="in" result="inside"/>
      <feComposite in="inside" in2="SourceGraphic" operator="arithmetic" k1="0" k2="0.75" k3="0.25" k4="0"/>
    </filter>
  </defs>
  <rect id="target" x="10" y="10" width="30" height="20" fill="black" filter="url(#grain)"/>
</svg>
)svg"sv;

constexpr auto PLAIN_DOC = R"svg(<?xml version="1.0" encoding="UTF-8"?>
<svg xmlns="http://www.w3.org/2000/svg" width="100" height="100">
  <rect id="target" x="10" y="10" width="30" height="20" fill="black"/>
</svg>
)svg"sv;

std::unique_ptr<SPDocument> loadDoc(std::string_view svg) {
    auto doc = SPDocument::createNewDocFromMem(svg);
    EXPECT_TRUE((bool)doc);
    doc->ensureUpToDate();
    return doc;
}

} // namespace

TEST(FilterGrainTest, DecodesSeed) {
    auto doc = loadDoc(GRAIN_DOC);
    auto filter = cast<SPFilter>(doc->getObjectById("grain"));
    ASSERT_TRUE(filter != nullptr);

    const auto params = Linea::FilterGrain::grain_params(filter);
    EXPECT_EQ(params.seed, 11);
}

TEST(FilterGrainTest, WritesSeed) {
    auto doc = loadDoc(PLAIN_DOC);
    auto item = cast<SPItem>(doc->getObjectById("target"));
    ASSERT_TRUE(item != nullptr);

    auto filter = Linea::FilterGrain::add_grain_to_item(item);
    ASSERT_TRUE(filter != nullptr);
    auto turbulence = filter->getRepr()->firstChild();
    ASSERT_TRUE(turbulence != nullptr);
    EXPECT_EQ(turbulence->getAttributeInt("seed"), 27);

    auto params = Linea::FilterGrain::grain_params(filter);
    params.seed = 19;
    ASSERT_EQ(Linea::FilterGrain::modify_filter_grain(item, params, filter), filter);
    EXPECT_EQ(turbulence->getAttributeInt("seed"), 19);
    EXPECT_EQ(Linea::FilterGrain::grain_params(filter).seed, 19);
}

TEST(FilterGrainTest, PlanExposesSeedAsSetting) {
    const auto& specs = Linea::AutoForm::specs(Linea::FilterGrain::grain_plan());
    const auto seed = std::find_if(specs.begin(), specs.end(), [](const auto& spec) {
        return spec.id == "seed";
    });
    ASSERT_NE(seed, specs.end());
    EXPECT_EQ(seed->type, Linea::AutoForm::FieldType::Integer);
    EXPECT_TRUE(seed->settingsOnly);
}
