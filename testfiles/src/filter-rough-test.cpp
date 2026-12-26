// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file filter-rough-test.cpp
 * Tests for the feTurbulence/feDisplacementMap rough filter helpers.
 */

#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <string_view>

#include "document.h"
#include "object/sp-filter.h"
#include "object/sp-item.h"
#include "util/cast.h"
#include "util/filter-display-info.h"
#include "util/filter-rough.h"
#include "xml/repr.h"

using namespace std::literals;

namespace {

constexpr auto ROUGH_DOC = R"svg(<?xml version="1.0" encoding="UTF-8"?>
<svg xmlns="http://www.w3.org/2000/svg" xmlns:inkscape="http://www.inkscape.org/namespaces/inkscape" width="100" height="100">
  <defs>
    <filter id="rough" x="-10%" y="-10%" width="120%" height="120%">
      <feTurbulence type="turbulence" baseFrequency="0.048" numOctaves="2" seed="4" result="noise"/>
      <feDisplacementMap in="SourceGraphic" in2="noise" scale="5.6" xChannelSelector="R" yChannelSelector="G"/>
    </filter>
  </defs>
  <rect id="target" x="10" y="10" width="30" height="20" fill="black" filter="url(#rough)"/>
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

TEST(FilterRoughTest, RecognizesAndDecodesAuthoredFilter) {
    auto doc = loadDoc(ROUGH_DOC);
    auto filter = cast<SPFilter>(doc->getObjectById("rough"));
    ASSERT_TRUE(filter != nullptr);

    EXPECT_TRUE(Linea::FilterRough::filter_repr_is_rough(filter->getRepr()));

    const auto params = Linea::FilterRough::rough_params(filter);
    EXPECT_DOUBLE_EQ(params.frequency, 0.048);
    EXPECT_EQ(params.octaves, 2);
    EXPECT_DOUBLE_EQ(params.strength, 0.35);
    EXPECT_EQ(params.seed, 4);
    EXPECT_EQ(params.type, "turbulence");

    auto item = cast<SPItem>(doc->getObjectById("target"));
    ASSERT_TRUE(item != nullptr);
    EXPECT_TRUE(filter->filter_uid.empty());
    const auto info = Linea::get_filter_display_info(item, filter);
    EXPECT_TRUE(info.is_rough);
    EXPECT_EQ(info.label, "Rough");
    EXPECT_DOUBLE_EQ(info.rough.strength, 0.35);
}

TEST(FilterRoughTest, AddWritesCanonicalPrimitives) {
    auto doc = loadDoc(PLAIN_DOC);
    auto item = cast<SPItem>(doc->getObjectById("target"));
    ASSERT_TRUE(item != nullptr);

    auto filter = Linea::FilterRough::add_rough_to_item(item);
    ASSERT_TRUE(filter != nullptr);
    EXPECT_EQ(filter->filter_uid, Linea::FilterRough::ROUGH_UID);
    ASSERT_TRUE(filter->getRepr() != nullptr);

    auto turbulence = filter->getRepr()->firstChild();
    ASSERT_TRUE(turbulence != nullptr);
    EXPECT_STREQ(turbulence->attribute("type").data(), "turbulence");
    EXPECT_DOUBLE_EQ(turbulence->getAttributeDouble("baseFrequency"), 0.040);
    EXPECT_EQ(turbulence->getAttributeInt("numOctaves"), 3);
    EXPECT_EQ(turbulence->getAttributeInt("seed"), 1);
    EXPECT_STREQ(turbulence->attribute("result").data(), "noise");

    auto displacement = turbulence->next();
    ASSERT_TRUE(displacement != nullptr);
    EXPECT_STREQ(displacement->attribute("in").data(), "SourceGraphic");
    EXPECT_STREQ(displacement->attribute("in2").data(), "noise");
    EXPECT_DOUBLE_EQ(displacement->getAttributeDouble("scale"), 6.4);
    EXPECT_STREQ(displacement->attribute("xChannelSelector").data(), "R");
    EXPECT_STREQ(displacement->attribute("yChannelSelector").data(), "G");
}

TEST(FilterRoughTest, ModifyRewritesParameters) {
    auto doc = loadDoc(PLAIN_DOC);
    auto item = cast<SPItem>(doc->getObjectById("target"));
    ASSERT_TRUE(item != nullptr);
    auto filter = Linea::FilterRough::add_rough_to_item(item);
    ASSERT_TRUE(filter != nullptr);

    Linea::FilterRough::RoughParams params;
    params.frequency = 0.1;
    params.octaves = 4;
    params.strength = 0.5;
    params.seed = 12;
    params.type = "fractalNoise";
    ASSERT_EQ(Linea::FilterRough::modify_filter_rough(item, params, filter), filter);

    const auto modified = Linea::FilterRough::rough_params(filter);
    EXPECT_DOUBLE_EQ(modified.frequency, 0.1);
    EXPECT_EQ(modified.octaves, 4);
    EXPECT_DOUBLE_EQ(modified.strength, 0.5);
    EXPECT_EQ(modified.seed, 12);
    EXPECT_EQ(modified.type, "fractalNoise");

    auto turbulence = filter->getRepr()->firstChild();
    ASSERT_TRUE(turbulence != nullptr);
    auto displacement = turbulence->next();
    ASSERT_TRUE(displacement != nullptr);
    EXPECT_DOUBLE_EQ(displacement->getAttributeDouble("scale"), 8.0);
}

TEST(FilterRoughTest, RejectsPrimitiveWiringDeviations) {
    std::string svg(ROUGH_DOC);
    const auto pos = svg.find("in=\"SourceGraphic\"");
    ASSERT_NE(pos, std::string::npos);
    svg.replace(pos, std::string_view("in=\"SourceGraphic\"").size(), "in=\"noise\"");

    auto doc = loadDoc(svg);
    auto filter = cast<SPFilter>(doc->getObjectById("rough"));
    ASSERT_TRUE(filter != nullptr);
    EXPECT_FALSE(Linea::FilterRough::filter_repr_is_rough(filter->getRepr()));
}

TEST(FilterRoughTest, PlanSeparatesInlineAndSettingsParameters) {
    const auto& specs = Linea::AutoForm::specs(Linea::FilterRough::rough_plan());
    ASSERT_EQ(specs.size(), 5);
    EXPECT_EQ(specs[0].id, "frequency");
    EXPECT_EQ(specs[1].id, "strength");
    EXPECT_EQ(specs[2].id, "type");
    EXPECT_EQ(specs[3].id, "octaves");
    EXPECT_EQ(specs[4].id, "seed");

    EXPECT_FALSE(specs[0].settingsOnly);
    EXPECT_FALSE(specs[1].settingsOnly);
    EXPECT_FALSE(specs[2].settingsOnly);
    EXPECT_TRUE(specs[3].settingsOnly);
    EXPECT_TRUE(specs[4].settingsOnly);
    EXPECT_EQ(specs[2].type, Linea::AutoForm::FieldType::Enum);
    EXPECT_EQ(specs[3].type, Linea::AutoForm::FieldType::Integer);
    EXPECT_EQ(specs[4].type, Linea::AutoForm::FieldType::Integer);
}
