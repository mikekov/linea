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

TEST_F(SPItemTest, IndependentStrokeTransformDoesNotAffectUnstrokedShapes) {
    StrokeTransformDrawing preview("<rect id='shape' x='20' y='20' width='40' height='40' fill='#00ff00'/>");
    auto node = preview.node("shape");
    node->setTransform(Geom::Scale(0.5, 1.5));
    const auto transformed = preview.render();
    node->setStrokeTransform(Geom::identity());
    EXPECT_EQ(preview.render(), transformed);
}
