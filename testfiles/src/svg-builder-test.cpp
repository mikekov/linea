// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * Test Linea::Extensions::Internal::SvgBuilder clipping behavior.
 */
/*
 * Authors:
 *   Devin
 *
 * Copyright (C) 2026 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include <gtest/gtest.h>
#include "document.h"
#include <GfxState.h>
#include <PDFDoc.h>
#include "extension/internal/pdfinput/svg-builder.h"
#include "extension/internal/pdfinput/poppler-transition-api.h"
#include "svg/svg.h"
#include "xml/repr.h"

using Linea::Extension::Internal::SvgBuilder;

namespace {

// Clip path element count under <defs>
int countClipPaths(Linea::XML::Node* root) {
    int count = 0;
    for (auto child = root->firstChild(); child; child = child->next()) {
        if (child->name() == std::string("svg:defs")) {
            for (auto clip = child->firstChild(); clip; clip = clip->next()) {
                if (clip->name() == std::string("svg:clipPath")) {
                    count++;
                }
            }
        }
    }
    return count;
}

} // namespace

class SvgBuilderTest : public ::testing::Test
{
public:
    PDFRectangle* page_bbox;
    GfxState* state;
    std::unique_ptr<SPDocument> doc;
    std::unique_ptr<SvgBuilder> builder;

    void SetUp() override {
        page_bbox = new PDFRectangle(0, 0, 100, 100);
        state = new _POPPLER_GFX_STATE(72, 72, *page_bbox, 0, false);
        doc = SPDocument::createNewDoc(nullptr, true);
        builder = std::make_unique<SvgBuilder>(doc.get(), (gchar*)"test", nullptr);
        // In by-xobject mode setClip() wraps following content in a detached
        // clip group that is only merged on popGroup(), which rewrites the
        // child's clip-path with the restored clip. by-layer applies clips
        // per-node, which keeps assertions observable.
        builder->setGroupBy("by-layer");
    }

    void TearDown() override {
        builder.reset();
        doc.reset();
        delete page_bbox;
        delete state;
    }

    // Draw a rectangle into the state's current path
    void setRectPath(double x1, double y1, double x2, double y2) {
        state->clearPath();
        state->moveTo(x1, y1);
        state->lineTo(x2, y1);
        state->lineTo(x2, y2);
        state->lineTo(x1, y2);
        state->closePath();
    }

    // The clip rectangle used by setClip() is the state's current path
    void setClipRect(double x1, double y1, double x2, double y2) {
        setRectPath(x1, y1, x2, y2);
        builder->setClip(state, clipNormal);
    }

    Linea::XML::Node* addRectPath(double x1, double y1, double x2, double y2) {
        setRectPath(x1, y1, x2, y2);
        builder->addPath(state, true, false);
        return doc->getReprRoot()->lastChild();
    }

    static std::string clipPathAttr(Linea::XML::Node* node) {
        auto attr = node->attribute("clip-path");
        return attr ? attr.data() : "";
    }

    // Bounding box of the geometry inside the clipPath referenced by
    // a "url(#id)" clip-path attribute.
    Geom::OptRect clipBounds(const std::string& url) {
        auto id = url.substr(5, url.size() - 6);
        for (auto c = doc->getReprRoot()->firstChild(); c; c = c->next()) {
            if (c->name() != std::string("svg:defs")) continue;
            for (auto clip = c->firstChild(); clip; clip = clip->next()) {
                auto attr = clip->attribute("id");
                if (attr && id == attr.data()) {
                    return sp_svg_read_pathv(clip->firstChild()->attribute("d").data()).boundsFast();
                }
            }
        }
        return Geom::OptRect();
    }
};

// A path partially outside the clip must get a clip-path attribute
// referencing a real clipPath element in <defs>.
TEST_F(SvgBuilderTest, ClipAppliedToPath) {
    setClipRect(0, 0, 10, 10);
    auto node = addRectPath(-5, -5, 20, 20);
    ASSERT_NE(node, nullptr);
    EXPECT_EQ(node->name(), "svg:path");

    auto clip_ref = clipPathAttr(node);
    ASSERT_TRUE(clip_ref.rfind("url(#", 0) == 0) << "clip-path was '" << clip_ref << "'";
    EXPECT_EQ(countClipPaths(doc->getReprRoot()), 1);
}

// A path fully inside the clip gets no clip-path attribute (it's already covered).
TEST_F(SvgBuilderTest, NoClipWhenFullyContained) {
    setClipRect(0, 0, 50, 50);
    auto node = addRectPath(10, 10, 20, 20);
    ASSERT_NE(node, nullptr);
    EXPECT_TRUE(clipPathAttr(node).empty());
}

// Regression test: the builder's doc-space clip cache must be invalidated
// when setClip() mutates the current ClipHistoryEntry in place — the entry
// pointer does not change, so a stale hit would return the previous clip.
TEST_F(SvgBuilderTest, ClipInvalidatedOnSetClip) {
    setClipRect(0, 0, 10, 10);
    auto p1 = addRectPath(-5, -5, 20, 20);
    auto ref1 = clipPathAttr(p1);
    ASSERT_FALSE(ref1.empty());

    // setClip() intersects with the current clip: (0,0)-(10,10) intersected
    // with (5,5)-(15,15) yields (5,5)-(10,10), a different clipping path.
    setClipRect(5, 5, 15, 15);
    auto p2 = addRectPath(-5, -5, 40, 40);
    auto ref2 = clipPathAttr(p2);
    ASSERT_FALSE(ref2.empty());
    EXPECT_NE(ref2, ref1);
    EXPECT_NE(clipBounds(ref2), clipBounds(ref1));
}

// save()/restore() delete and reallocate ClipHistoryEntry objects, so a
// pointer-keyed cache could hit a recycled address with different clip
// content. After restoring, paths must be clipped by the original clip.
TEST_F(SvgBuilderTest, ClipStableAcrossSaveRestore) {
    setClipRect(0, 0, 10, 10);
    auto p1 = addRectPath(-5, -5, 20, 20);
    auto ref1 = clipPathAttr(p1);
    ASSERT_FALSE(ref1.empty());

    builder->saveState(state);
    setClipRect(2, 2, 8, 8);
    builder->restoreState(state);

    builder->saveState(state);
    auto p2 = addRectPath(-5, -5, 20, 20);
    auto ref2 = clipPathAttr(p2);
    ASSERT_FALSE(ref2.empty());

    // The flattened clip may serialize with reversed winding, so compare
    // geometry, not the deduped node id.
    EXPECT_EQ(clipBounds(ref2), clipBounds(ref1))
        << "clip after save/restore should cover the original region";
}
