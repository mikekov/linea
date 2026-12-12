// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * SPGroup test
 *//*
 * Authors: see git history
 *
 * Copyright (C) 2024 Authors
 *
 * Released under GNU GPL version 2 or later, read the file 'COPYING' for more information
 */

#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <vector>
#include <2geom/pathvector.h>

#include "document.h"
#include "display/drawing.h"
#include "display/drawing-context.h"
#include "inkscape.h"
#include "object/sp-item.h"
#include "object/sp-root.h"
#include "object/sp-text.h"
#include "object/sp-flowtext.h"
#include "preferences.h"
#include "style.h"
#include "svg/svg.h"

using namespace Inkscape;
using namespace std::literals;

class SPItemTest : public ::testing::Test
{
protected:
    void SetUp() override
    {
        // setup hidden dependency
        Application::create(false);
    }
};

TEST_F(SPItemTest, getClipPathVector)
{
    constexpr auto svg = R"""(<?xml version="1.0"?>
<svg width="100" height="100">
  <defs id="defs1">
    <clipPath clipPathUnits="userSpaceOnUse" id="clipPath1">
      <rect id="cliprect1" width="34.33456" height="33.829079" x="13.165109" y="13.165109" transform="translate(10,10)" />
    </clipPath>
    <clipPath clipPathUnits="userSpaceOnUse" id="clipPath2">
      <rect id="cliprect2" width="33.794209" height="33.794209" x="0" y="0" transform="translate(10,10)" />
    </clipPath>
    <clipPath clipPathUnits="userSpaceOnUse" id="clipPath3">
      <rect id="cliprect3" width="30.837675" height="30.837675" x="0" y="0" transform="translate(10,10)" />
    </clipPath>
  </defs>
  <g id="group1" transform="translate(10,10)" clip-path="url(#clipPath1)">
    <g id="group2" transform="translate(10,10)" clip-path="url(#clipPath2)">
      <rect id="rect1" x="0" y="0" width="50" height="50" clip-path="url(#clipPath3)" style="fill: blue" />
    </g>
  </g>
  <g id="group3" transform="translate(-10,-10)" clip-path="url(#clipPath1)">
    <rect id="rect2" x="0" y="0" width="50" height="50" style="fill: red" />
  </g>
</svg>)"""sv;

    auto doc = SPDocument::createNewDocFromMem(svg);

    // This has to be run or all the path vectors are empty.
    doc->ensureUpToDate();

    // Item with no clip.
    auto no_item = cast<SPItem>(doc->getObjectById("rect2"));
    ASSERT_FALSE(no_item->getClipPathVector().has_value());
    
    auto parent = cast<SPItem>(doc->getObjectById("group3"));
    auto pathv1 = no_item->getClipPathVector(parent);
    auto pathv2 = parent->getClipPathVector();
    ASSERT_FALSE(pathv1->empty());
    ASSERT_FALSE(pathv2->empty());
    ASSERT_EQ(sp_svg_write_path(*pathv1), sp_svg_write_path(*pathv2));

    auto r_item = cast<SPItem>(doc->getObjectById("rect1"));
    auto pathv3 = r_item->getClipPathVector();
    ASSERT_EQ(sp_svg_write_path(*pathv3), "M 10,10 H 40.837675 V 40.837675 H 10 Z");

    auto r_parent = cast<SPItem>(doc->getObjectById("group1"));
    auto pathv4 = r_item->getClipPathVector(r_parent);
    ASSERT_EQ(sp_svg_write_path(*pathv4), "M 13.16601563,13.16601563 V 40.83789062 H 40.83789062 V 13.16601563 Z");
}

namespace {

class StrokeTransformDrawing {
public:
    explicit StrokeTransformDrawing(const std::string& contents)
        : document(SPDocument::createNewDocFromMem(
              "<svg xmlns='http://www.w3.org/2000/svg' width='256' height='256'>" + contents + "</svg>")) {
        document->ensureUpToDate();
        key = SPItem::display_key_new(1);
        drawing.setRoot(document->getRoot()->invoke_show(drawing, key, SP_ITEM_SHOW_DISPLAY));
    }

    ~StrokeTransformDrawing() {
        document->getRoot()->invoke_hide(key);
    }

    DrawingItem* node(const char* id) {
        return cast<SPItem>(document->getObjectById(id))->get_arenaitem(key);
    }

    std::vector<unsigned char> render(const Geom::Affine& view = Geom::identity()) {
        drawing.update(Geom::IntRect::infinite(), view);
        auto surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 256, 256);
        {
            DrawingContext context(surface, Geom::Point(0, 0));
            drawing.render(context, Geom::IntRect::from_xywh(0, 0, 256, 256));
        }
        cairo_surface_flush(surface);
        auto data = cairo_image_surface_get_data(surface);
        const auto size = cairo_image_surface_get_stride(surface) * 256;
        std::vector<unsigned char> pixels(data, data + size);
        cairo_surface_destroy(surface);
        return pixels;
    }

    std::unique_ptr<SPDocument> document;
    Drawing drawing;
    unsigned key;
};

}

TEST_F(SPItemTest, IndependentStrokeTransformMatchesResizedGeometry) {
    for (const auto order : {"normal", "stroke fill"}) {
        SCOPED_TRACE(order);
        const auto style = std::string("fill='#00ff00' stroke='#000000' stroke-width='4' ") +
                           "stroke-dasharray='8 4' style='paint-order:" + order + "'";
        StrokeTransformDrawing preview("<g transform='translate(40 10) rotate(10)'>"
                                       "<path id='shape' d='M20 20H60V60H20Z' " + style + "/></g>");
        StrokeTransformDrawing reference("<g transform='translate(40 10) rotate(10)'>"
                                         "<path d='M10 30H30V90H10Z' " + style + "/></g>");
        auto node = preview.node("shape");
        node->setTransform(Geom::Scale(0.5, 1.5));
        node->setStrokeTransform(Geom::identity());
        EXPECT_EQ(preview.render(), reference.render());
        EXPECT_EQ(preview.render(Geom::Scale(2)), reference.render(Geom::Scale(2)));
        auto item = cast<SPItem>(preview.document->getObjectById("shape"));
        EXPECT_EQ(item->transform, Geom::identity());
        EXPECT_STREQ(item->getAttribute("d"), "M20 20H60V60H20Z");
    }
}

TEST_F(SPItemTest, IndependentStrokeTransformPropagatesAndClears) {
    StrokeTransformDrawing preview("<g id='group'><rect id='shape' x='20' y='20' width='40' height='40' "
                                   "fill='none' stroke='#000000' stroke-width='4'/></g>");
    StrokeTransformDrawing reference("<rect x='10' y='30' width='20' height='60' "
                                     "fill='none' stroke='#000000' stroke-width='4'/>");
    auto group = preview.node("group");
    group->setTransform(Geom::Scale(0.5, 1.5));
    const auto transformed = preview.render();
    group->setStrokeTransform(Geom::identity());
    EXPECT_EQ(preview.render(), reference.render());
    EXPECT_EQ(preview.node("shape")->strokeCtm(), Geom::identity());
    group->setStrokeTransform(std::nullopt);
    EXPECT_EQ(preview.render(), transformed);
}

TEST_F(SPItemTest, IndependentStrokeTransformUpdatesBoundsAndPicking) {
    StrokeTransformDrawing preview("<rect id='shape' x='20' y='20' width='40' height='40' "
                                   "fill='none' stroke='#000000' stroke-width='4' stroke-linejoin='round'/>");
    auto node = preview.node("shape");
    node->setTransform(Geom::Scale(0.25, 2));
    node->setStrokeTransform(Geom::identity());
    preview.render();
    ASSERT_TRUE(node->bbox());
    EXPECT_LE(node->bbox()->left(), 3);
    EXPECT_GE(node->bbox()->right(), 17);
    EXPECT_EQ(node->pick(Geom::Point(3.5, 80), 0, {}, DrawingItem::PICK_NORMAL), node);
    EXPECT_EQ(node->pick(Geom::Point(1, 80), 0, {}, DrawingItem::PICK_NORMAL), nullptr);
}

TEST_F(SPItemTest, IndependentStrokeTransformDefersDuringSnapshot) {
    StrokeTransformDrawing preview("<rect id='shape' x='20' y='20' width='40' height='40' "
                                   "fill='none' stroke='#000000' stroke-width='4'/>");
    auto node = preview.node("shape");
    node->setTransform(Geom::Scale(0.5, 1.5));
    const auto transformed = preview.render();
    preview.drawing.snapshot();
    node->setStrokeTransform(Geom::identity());
    EXPECT_EQ(node->strokeCtm(), node->ctm());
    preview.drawing.unsnapshot();
    EXPECT_NE(preview.render(), transformed);
    EXPECT_EQ(node->strokeCtm(), Geom::identity());
}

TEST_F(SPItemTest, IndependentStrokeTransformPreservesVectorEffect) {
    StrokeTransformDrawing preview("<rect id='shape' x='20' y='20' width='40' height='40' "
                                   "fill='none' stroke='#000000' stroke-width='4' "
                                   "vector-effect='non-scaling-stroke'/>");
    auto node = preview.node("shape");
    node->setTransform(Geom::Scale(0.5, 1.5));
    const auto transformed = preview.render(Geom::Scale(2));
    node->setStrokeTransform(Geom::identity());
    EXPECT_EQ(preview.render(Geom::Scale(2)), transformed);
}

TEST_F(SPItemTest, IndependentStrokeTransformAppliesToText) {
    StrokeTransformDrawing preview("<text id='shape' x='20' y='40' font-size='20' "
                                   "fill='none' stroke='#000000' stroke-width='2'>Test</text>");
    StrokeTransformDrawing reference("<text x='40' y='80' font-size='40' "
                                     "fill='none' stroke='#000000' stroke-width='2'>Test</text>");
    auto node = preview.node("shape");
    node->setTransform(Geom::Scale(2));
    node->setStrokeTransform(Geom::identity());
    EXPECT_EQ(preview.render(), reference.render());
}

class TransformPlanTest : public SPItemTest {
protected:
    void SetUp() override {
        SPItemTest::SetUp();
        preserve = Preferences::get()->getBool("/options/preservetransform/value", false);
        Preferences::get()->setBool("/options/preservetransform/value", false);
    }

    void TearDown() override {
        Preferences::get()->setBool("/options/preservetransform/value", preserve);
    }

    static std::unique_ptr<SPDocument> makeDocument(const std::string& contents) {
        auto document = SPDocument::createNewDocFromMem(
            "<svg xmlns='http://www.w3.org/2000/svg' "
            "xmlns:sodipodi='http://sodipodi.sourceforge.net/DTD/sodipodi-0.dtd' "
            "xmlns:inkscape='http://www.inkscape.org/namespaces/inkscape' "
            "xmlns:xlink='http://www.w3.org/1999/xlink' width='256' height='256'>" +
            contents + "</svg>");
        document->ensureUpToDate();
        return document;
    }

    bool preserve;
};

TEST_F(TransformPlanTest, PredictsCommittedResidualWithoutMutatingGeometry) {
    const std::vector<std::string> elements{
        "<rect id='item' x='20' y='20' width='40' height='40'/>",
        "<ellipse id='item' cx='40' cy='40' rx='20' ry='10'/>",
        "<circle id='item' cx='40' cy='40' r='20'/>",
        "<line id='item' x1='20' y1='20' x2='60' y2='60'/>",
        "<path id='item' d='M20 20H60V60H20Z'/>",
        "<image id='item' x='20' y='20' width='40' height='40'/>",
        "<text id='item' x='20' y='40' font-size='20'>Test</text>",
        "<g id='item'><rect width='40' height='40'/></g>",
        "<defs><inkscape:perspective id='perspective' sodipodi:type='inkscape:persp3d' "
        "inkscape:vp_x='-634.14385 : 483.39662 : 1' inkscape:vp_y='0 : 1000 : 0' "
        "inkscape:vp_z='-424.14385 : 483.39662 : 1' inkscape:persp3d-origin='-529.14385 : 433.89662 : 1'/>"
        "</defs><g id='item' sodipodi:type='inkscape:box3d' inkscape:perspectiveID='#perspective' "
        "inkscape:corner0='-0.95198052 : 0.063537471 : 0 : 1' "
        "inkscape:corner7='-0.93345782 : 0.056052584 : 0.25 : 1'/>",
        "<polygon id='item' points='20,20 60,20 60,60'/>",
        "<polyline id='item' points='20,20 60,20 60,60'/>",
        "<defs><rect id='original' width='40' height='40'/></defs><use id='item' xlink:href='#original'/>",
        "<flowRoot id='item' font-size='20'><flowRegion><rect width='100' height='100'/></flowRegion>"
        "<flowPara>Test</flowPara></flowRoot>",
        "<path id='item' sodipodi:type='star' sodipodi:sides='5' sodipodi:cx='40' sodipodi:cy='40' "
        "sodipodi:r1='20' sodipodi:r2='10' sodipodi:arg1='0' sodipodi:arg2='0.62831853'/>",
        "<path id='item' sodipodi:type='spiral' sodipodi:cx='40' sodipodi:cy='40' "
        "sodipodi:expansion='1' sodipodi:revolution='3' sodipodi:radius='20' sodipodi:argument='0' "
        "sodipodi:t0='0'/>"
    };
    const std::vector<Geom::Affine> transforms{
        Geom::Scale(0.5, 1.5), Geom::Scale(2), Geom::Translate(5, 8),
        Geom::Rotate(0.3), Geom::Scale(-0.5, 1.5), Geom::Scale(0, 1.5),
        Geom::Affine(1, 0.3, 0.4, 1, 5, 8), Geom::Affine(1, 1e-7, 0, 1, 0, 0)
    };
    for (const auto& element : elements) {
        SCOPED_TRACE(element);
        for (const auto& transform : transforms) {
            auto document = makeDocument(element);
            auto item = cast<SPItem>(document->getObjectById("item"));
            ASSERT_TRUE(item);
            const auto bounds = item->geometricBounds();
            const auto plan = item->planTransform(transform);
            EXPECT_EQ(item->transform, Geom::identity());
            EXPECT_EQ(item->geometricBounds(), bounds);
            EXPECT_EQ(item->planTransform(transform).residual, plan.residual);
            if (const auto absorbed = plan.absorbedTransform()) {
                EXPECT_TRUE(Geom::are_near(*absorbed * plan.residual, transform, 1e-9));
            }
            item->doWriteTransform(plan, nullptr, false);
            EXPECT_TRUE(Geom::are_near(item->transform, plan.storedTransform(), 1e-9));
        }
    }
}

TEST_F(TransformPlanTest, DistinguishesPaintedDormantAndAbsentStroke) {
    auto document = makeDocument(
        "<rect id='painted' width='40' height='40' stroke='black' stroke-width='4'/>"
        "<rect id='dormant' width='40' height='40' stroke='none' stroke-width='4'/>"
        "<rect id='absent' width='40' height='40'/>"
        "<rect id='zero' width='40' height='40' stroke='black' stroke-width='0'/>");
    const auto stroke = [&](const char* id) {
        return cast<SPItem>(document->getObjectById(id))->planTransform(Geom::Scale(0.5)).stroke;
    };
    EXPECT_EQ(stroke("painted"), ItemTransformPlan::Stroke::Painted);
    EXPECT_EQ(stroke("dormant"), ItemTransformPlan::Stroke::Dormant);
    EXPECT_EQ(stroke("absent"), ItemTransformPlan::Stroke::None);
    EXPECT_EQ(stroke("zero"), ItemTransformPlan::Stroke::Dormant);
}

TEST_F(TransformPlanTest, HonorsTransformPreservationAndObjectState) {
    auto document = makeDocument(
        "<defs><clipPath id='clip'><rect width='40' height='40'/></clipPath>"
        "<mask id='mask'><rect width='40' height='40' fill='white'/></mask>"
        "<filter id='filter'><feGaussianBlur stdDeviation='2'/></filter></defs>"
        "<rect id='plain' width='40' height='40'/>"
        "<rect id='clipped' width='40' height='40' clip-path='url(#clip)'/>"
        "<rect id='masked' width='40' height='40' mask='url(#mask)'/>"
        "<rect id='filtered' width='40' height='40' filter='url(#filter)'/>");
    const auto item = [&](const char* id) { return cast<SPItem>(document->getObjectById(id)); };
    EXPECT_TRUE(item("plain")->planTransform(Geom::Scale(0.5)).embeds());
    for (const auto id : {"clipped", "masked", "filtered"}) {
        EXPECT_FALSE(item(id)->planTransform(Geom::Scale(0.5)).embeds());
    }
    EXPECT_TRUE(item("filtered")->planTransform(Geom::Translate(5, 8)).embeds());
    Preferences::get()->setBool("/options/preservetransform/value", true);
    EXPECT_FALSE(item("plain")->planTransform(Geom::Scale(0.5)).embeds());
}

TEST_F(TransformPlanTest, ReportsGeometryAndResidualStrategies) {
    auto document = makeDocument(
        "<rect id='rect' width='40' height='40'/>"
        "<path id='path' d='M0 0H40V40Z'/>"
        "<text id='text' font-size='20'>Test</text>"
        "<g id='group'><rect width='40' height='40'/></g>");
    const Geom::Affine transform = Geom::Scale(0.5, 2);
    const auto plan = [&](const char* id) {
        return cast<SPItem>(document->getObjectById(id))->planTransform(transform);
    };
    EXPECT_EQ(plan("rect").geometry, ItemTransformPlan::Geometry::Rebuild);
    EXPECT_EQ(plan("rect").scale, Geom::Point(0.5, 2));
    EXPECT_EQ(plan("rect").residual, Geom::identity());
    EXPECT_EQ(plan("path").geometry, ItemTransformPlan::Geometry::Transform);
    EXPECT_EQ(plan("path").residual, Geom::identity());
    EXPECT_EQ(plan("text").geometry, ItemTransformPlan::Geometry::Rebuild);
    EXPECT_EQ(plan("text").scale, Geom::Point(1, 1));
    EXPECT_EQ(plan("text").residual, transform);
    EXPECT_EQ(plan("group").geometry, ItemTransformPlan::Geometry::Retain);
    EXPECT_EQ(plan("group").residual, transform);
    auto rect = cast<SPItem>(document->getObjectById("rect"));
    rect->style->stroke.setColor(Colors::Color::black());
    rect->style->stroke_extensions.hairline = true;
    EXPECT_EQ(rect->planTransform(transform).stroke, ItemTransformPlan::Stroke::Hairline);
}

TEST_F(TransformPlanTest, LiveEffectStateIsEvaluatedForEachPlan) {
    auto document = makeDocument(
        "<defs><inkscape:path-effect id='effect' effect='spiro' is_visible='true' lpeversion='1'/></defs>"
        "<path id='item' d='M0 0L40 0L40 40' inkscape:original-d='M0 0L40 0L40 40' "
        "inkscape:path-effect='#effect'/>");
    auto item = cast<SPItem>(document->getObjectById("item"));
    EXPECT_FALSE(item->planTransform(Geom::Scale(0.5)).embeds());
    item->setAttribute("inkscape:path-effect", nullptr);
    document->ensureUpToDate();
    EXPECT_TRUE(item->planTransform(Geom::Scale(0.5)).embeds());
}

TEST_F(TransformPlanTest, ExistingTransformIsIncludedInThePlan) {
    auto document = makeDocument("<rect id='item' x='20' y='20' width='40' height='40' transform='rotate(30)'/>");
    auto item = cast<SPItem>(document->getObjectById("item"));
    const auto original = item->transform;
    const Geom::Affine target = original * Geom::Scale(0.5, 1.5);
    const auto plan = item->planTransform(target);
    ASSERT_TRUE(plan.embeds());
    EXPECT_FALSE(plan.residual.isIdentity());
    EXPECT_EQ(item->transform, original);
    EXPECT_TRUE(Geom::are_near(plan.paint_transform * plan.residual, target, 1e-9));
    item->doWriteTransform(plan, nullptr, false);
    EXPECT_TRUE(Geom::are_near(item->transform, plan.storedTransform(), 1e-9));
}

TEST_F(TransformPlanTest, ExplicitPlanCommitDoesNotReevaluateStrategy) {
    auto document = makeDocument("<rect id='item' width='40' height='40'/>");
    auto item = cast<SPItem>(document->getObjectById("item"));
    const auto plan = item->planTransform(Geom::Scale(0.5));
    ASSERT_TRUE(plan.embeds());
    Preferences::get()->setBool("/options/preservetransform/value", true);
    item->doWriteTransform(plan, nullptr, false);
    EXPECT_EQ(item->transform, Geom::identity());
    EXPECT_STREQ(item->getAttribute("width"), "20");
}

TEST_F(TransformPlanTest, PlanningDoesNotConsumeTextPathOptimization) {
    for (const auto length : {"", " textLength='100'"}) {
        auto document = makeDocument(
            "<defs><path id='baseline' d='M0 40H200'/></defs><text id='item' font-size='20'" +
            std::string(length) + "><textPath xlink:href='#baseline'>Test</textPath></text>");
        auto text = cast<SPText>(document->getObjectById("item"));
        ASSERT_TRUE(text);
        EXPECT_FALSE(text->planTransform(Geom::Scale(2)).embeds());
        text->optimizeTextpathText();
        const auto first = text->planTransform(Geom::Scale(2));
        EXPECT_TRUE(first.consume_optimization);
        EXPECT_EQ(first.embeds(), std::string(length).empty());
        EXPECT_TRUE(text->planTransform(Geom::Scale(2)).consume_optimization);
        text->doWriteTransform(Geom::Scale(2), nullptr, false);
        EXPECT_FALSE(text->planTransform(Geom::Scale(2)).consume_optimization);
        EXPECT_FALSE(text->planTransform(Geom::Scale(2)).embeds());
    }
}

TEST_F(TransformPlanTest, PlanningDoesNotConsumeFlowTextOptimization) {
    auto document = makeDocument(
        "<flowRoot id='item' font-size='20'><flowRegion><rect width='100' height='100'/></flowRegion>"
        "<flowPara>Test</flowPara></flowRoot>");
    auto text = cast<SPFlowtext>(document->getObjectById("item"));
    ASSERT_TRUE(text);
    const Geom::Affine transform = Geom::Scale(2) * Geom::Translate(5, 8);
    EXPECT_FALSE(text->planTransform(transform).embeds());
    text->optimizeScaledText();
    EXPECT_TRUE(text->planTransform(transform).embeds());
    EXPECT_TRUE(text->planTransform(transform).embeds());
    EXPECT_TRUE(text->_optimizeScaledText);
    text->doWriteTransform(transform, nullptr, false);
    EXPECT_FALSE(text->_optimizeScaledText);
}

TEST_F(SPItemTest, IndependentStrokeTransformDoesNotAffectUnstrokedShapes) {
    StrokeTransformDrawing preview("<rect id='shape' x='20' y='20' width='40' height='40' fill='#00ff00'/>");
    auto node = preview.node("shape");
    node->setTransform(Geom::Scale(0.5, 1.5));
    const auto transformed = preview.render();
    node->setStrokeTransform(Geom::identity());
    EXPECT_EQ(preview.render(), transformed);
}
