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

#include "object/sp-item.h"

#include <QDoubleSpinBox>
#include <memory>
#include <string>
#include <vector>
#include <gtest/gtest.h>
#include <2geom/pathvector.h>

#include "actions/action-registry.h"
#include "desktop.h"
#include "display/drawing-context.h"
#include "display/drawing-shape.h"
#include "display/drawing.h"
#include "document.h"
#include "inkscape.h"
#include "object/object-set.h"
#include "object/sp-flowtext.h"
#include "object/sp-root.h"
#include "object/sp-text.h"
#include "preferences.h"
#include "props/property-def.h"
#include "props/binder.h"
#include "qt/ui/node-widget.h"
#include "qt/ui/number-edit.h"
#include "qt/ui/text-panel.h"
#include "selection.h"
#include "style.h"
#include "svg/svg.h"
#include "util/transform-objects.h"
#include "util/units.h"
#include "xml/repr.h"

using namespace Linea;
using namespace std::literals;

class SPItemTest : public ::testing::Test {
protected:
    void SetUp() override {
        // setup hidden dependency
        Application::create(false);
    }

    // this is mm-based A4 document with a 1:1 scale (viewbox = width x height in mm);
    // unit-less values are in mm
    std::unique_ptr<SPDocument> documentWithDisplayUnits(const std::string& shape) {
        return SPDocument::createNewDocFromMem(
            R"svg(<svg xmlns="http://www.w3.org/2000/svg"
                 xmlns:inkscape="http://www.inkscape.org/namespaces/inkscape"
                 xmlns:sodipodi="http://sodipodi.sourceforge.net/DTD/sodipodi-0.dtd"
                 width="210mm" height="297mm" viewBox="0 0 210 297">
              <sodipodi:namedview id="view" inkscape:document-units="mm"/>
              <g transform="scale(2 3)">)svg" +
            shape + "</g></svg>");
    }

    // this is mm-based A4 document with a CSS-pixel scale; internal sizes are in pixels
    // unit-less values are in pixels
    std::unique_ptr<SPDocument> documentWithScaledUnits(const std::string& shape) {
        return SPDocument::createNewDocFromMem(
            R"svg(<svg xmlns="http://www.w3.org/2000/svg"
                 xmlns:inkscape="http://www.inkscape.org/namespaces/inkscape"
                 xmlns:sodipodi="http://sodipodi.sourceforge.net/DTD/sodipodi-0.dtd"
                 width="210mm" height="297mm" viewBox="0 0 793.7007874 1122.51968504">
              <sodipodi:namedview id="view" inkscape:document-units="mm"/>
              <g transform="scale(2 3)">)svg" +
            shape + "</g></svg>");
    }
};

TEST_F(SPItemTest, RectangleRadiusPropertiesUseDisplayUnits) {
    auto doc = documentWithDisplayUnits(
        R"(<rect id="rect" width="80" height="80" rx="10" ry="20"/>)");
    ASSERT_TRUE(doc);
    doc->ensureUpToDate();
    auto rect = cast<SPRect>(doc->getObjectById("rect"));
    ASSERT_TRUE(rect);
    for (auto unit : {"mm", "px", "in"}) {
        SCOPED_TRACE(unit);
        doc->getObjectById("view")->setAttribute("inkscape:document-units", unit);
        rect->setRx(true, 10);
        rect->setRy(true, 20);
        doc->ensureUpToDate();
        ASSERT_EQ(doc->getDisplayUnit()->abbr, unit);
        const auto factor = Util::Quantity::convert(1, "mm", unit);
        Props::SelectionState state;
        Props::merge_item(state, rect);
        EXPECT_NEAR(state.element.rect_rx.value(), 20 * factor, 1e-9);
        EXPECT_NEAR(state.element.rect_ry.value(), 60 * factor, 1e-9);
        const Props::EditTarget target(rect);
        Props::rect_rx.apply(target, 5 * factor);
        Props::rect_ry.apply(target, 9 * factor);
        doc->ensureUpToDate();
        EXPECT_NEAR(rect->rx.computed, 2.5, 1e-9);
        EXPECT_NEAR(rect->ry.computed, 3, 1e-9);
        Props::SelectionState edited;
        Props::merge_item(edited, rect);
        EXPECT_NEAR(edited.element.rect_rx.value(), 5 * factor, 1e-9);
        EXPECT_NEAR(edited.element.rect_ry.value(), 9 * factor, 1e-9);
        Props::rect_rx.apply(target, 0.0);
        Props::rect_ry.apply(target, 0.0);
        EXPECT_TRUE(rect->getRepr()->attribute("rx").missing());
        EXPECT_TRUE(rect->getRepr()->attribute("ry").missing());
    }
}

TEST_F(SPItemTest, EllipseLengthPropertiesUseDisplayUnits) {
    auto doc =
        documentWithDisplayUnits(R"(<ellipse id="ellipse" cx="10" cy="20" rx="4" ry="6"/>)");
    ASSERT_TRUE(doc);
    auto ellipse = cast<SPGenericEllipse>(doc->getObjectById("ellipse"));
    ASSERT_TRUE(ellipse);
    struct LengthCase {
        const Props::PropertyDef<double>* property;
        const char* attribute;
        SVGLength* length;
        double initial;
        double displayed;
        double edited;
        double stored;
    };
    const LengthCase cases[] = {
        {&Props::ellipse_cx, "cx", &ellipse->cx, 10, 20, -5, -2.5},
        {&Props::ellipse_cy, "cy", &ellipse->cy, 20, 60, -9, -3},
        {&Props::ellipse_rx, "rx", &ellipse->rx, 4, 8, 10, 5},
        {&Props::ellipse_ry, "ry", &ellipse->ry, 6, 18, 12, 4},
    };
    const Props::EditTarget target(ellipse);
    for (auto unit : {"mm", "px", "in"}) {
        SCOPED_TRACE(unit);
        doc->getObjectById("view")->setAttribute("inkscape:document-units", unit);
        for (const auto& entry : cases) {
            ellipse->getRepr()->setAttributeSvgDouble(entry.attribute, entry.initial);
        }
        doc->ensureUpToDate();
        ASSERT_EQ(doc->getDisplayUnit()->abbr, unit);
        const auto factor = Util::Quantity::convert(1, "mm", unit);
        Props::SelectionState state;
        Props::merge_item(state, ellipse);
        for (const auto& entry : cases) {
            SCOPED_TRACE(entry.attribute);
            EXPECT_NEAR(entry.property->get(state).value(), entry.displayed * factor, 1e-9);
            entry.property->apply(target, entry.edited * factor);
        }
        doc->ensureUpToDate();
        Props::SelectionState edited;
        Props::merge_item(edited, ellipse);
        for (const auto& entry : cases) {
            SCOPED_TRACE(entry.attribute);
            EXPECT_NEAR(entry.length->computed, entry.stored, 1e-9);
            EXPECT_NEAR(entry.property->get(edited).value(), entry.edited * factor, 1e-9);
        }
        for (auto property : {&Props::ellipse_rx, &Props::ellipse_ry}) {
            property->apply(target, 0.0);
            property->apply(target, -1.0);
        }
        doc->ensureUpToDate();
        EXPECT_NEAR(ellipse->rx.computed, 5, 1e-9);
        EXPECT_NEAR(ellipse->ry.computed, 4, 1e-9);
        Props::ellipse_cx.apply(target, 0.0);
        Props::ellipse_cy.apply(target, 0.0);
        doc->ensureUpToDate();
        EXPECT_DOUBLE_EQ(ellipse->cx.computed, 0);
        EXPECT_DOUBLE_EQ(ellipse->cy.computed, 0);
    }
}

TEST_F(SPItemTest, NodeWidgetUsesDisplayUnits) {
    auto doc = documentWithDisplayUnits("");
    ASSERT_TRUE(doc);
    doc->ensureUpToDate();
    SPDesktop desktop(doc->getNamedView());
    auto& registry = ActionRegistry::get();
    for (auto id :
         {"node-show-outline", "node-show-handles", "node-show-transform-handles",
          "node-edit-mask", "node-edit-clip"}) {
        if (!registry.hasAction(id)) {
            registry.createAction(ActionSpec<>{id, id, {}, id, nullptr}, [] {});
        }
    }
    UI::NodeWidget widget;
    for (auto unit : {"mm", "px", "in"}) {
        SCOPED_TRACE(unit);
        doc->getObjectById("view")->setAttribute("inkscape:document-units", unit);
        doc->ensureUpToDate();
        widget.setDesktop(&desktop);
        for (auto name : {"nodeXEdit", "nodeYEdit", "distanceEdit"}) {
            SCOPED_TRACE(name);
            auto edit = widget.findChild<UI::NumberEdit*>(name);
            ASSERT_TRUE(edit);
            auto spin = edit->findChild<QDoubleSpinBox*>();
            ASSERT_TRUE(spin);
            edit->setValue(96);
            EXPECT_NEAR(spin->value(), Util::Quantity::convert(96, "px", unit), 1e-5);
            double changed = 0;
            const auto connection = QObject::connect(
                edit, &UI::NumberEdit::valueChanged,
                [&changed](double value) { changed = value; });
            spin->setValue(Util::Quantity::convert(192, "px", unit));
            EXPECT_NEAR(changed, 192, 1e-4);
            EXPECT_NEAR(edit->value(), 192, 1e-4);
            QObject::disconnect(connection);
        }
    }
    widget.setDesktop(nullptr);
    for (auto name : {"nodeXEdit", "nodeYEdit", "distanceEdit"}) {
        auto edit = widget.findChild<UI::NumberEdit*>(name);
        EXPECT_DOUBLE_EQ(edit->factor(), 1);
    }
}

TEST_F(SPItemTest, TypographyUnitBindings) {
    const std::string svg = R"(<text id="text" style="font-size:12px;line-height:150%">Text</text>)";
    for (auto scaled_units : {false, true}) {
        SCOPED_TRACE(scaled_units ? "documentWithScaledUnits" : "documentWithDisplayUnits");
        auto doc = scaled_units ? documentWithScaledUnits(svg) : documentWithDisplayUnits(svg);
        ASSERT_TRUE(doc);
        doc->ensureUpToDate();
        SPDesktop desktop(doc->getNamedView());
        Props::SelectionStateModel model(&desktop);
        desktop.getSelection()->set(cast<SPItem>(doc->getObjectById("text")));
        QCoreApplication::processEvents();
        Props::Editor editor(&desktop, SP_OBJECT_USER_MODIFIED_TAG_1);
        Props::Binder binder(&model, &editor);
        UI::NumberEdit font;
        UI::NumberEdit height;
        font.setDecimals(6);
        height.setDecimals(6);
        font.setRange(0, 100000);
        height.setRange(-1, 100000);
        UI::UnitTracker font_units(Util::UNIT_TYPE_LINEAR);
        UI::UnitTracker height_units(Util::UNIT_TYPE_LINEAR);
        height_units.prependUnit(Util::Unit::create("lines"));
        for (auto unit : {"%", "em", "ex"}) {
            height_units.addUnit(Util::UnitTable::get().getUnit(unit));
        }
        font_units.setActiveUnitByAbbr("px");
        height_units.setActiveUnitByAbbr("%");
        binder.bind(Props::font_size, Props::UnitEdit{&font, &font_units, Props::UnitStrategy::ConvertFromPx});
        binder.bind(Props::line_height, Props::UnitEdit{
            &height, &height_units, Props::UnitStrategy::PreserveLineHeightUnit,
            [&model](double value, int unit, const Util::Unit* display_unit) {
                return unit == unit_to_css_unit(display_unit) ? value : convert_lineheight_between_units(
                    value, unit, display_unit, model.state().typography.font_size.value().value);
            }});
        const auto px = model.state().typography.font_size.value().value;
        for (auto unit : {"pt", "mm", "px"}) {
            font_units.setActiveUnitByAbbr(unit);
            EXPECT_NEAR(font.value(), Util::Quantity::convert(px, "px", unit), 1e-6);
        }
        EXPECT_EQ(height_units.getActiveUnit()->abbr, "%");
        EXPECT_NEAR(height.value(), 150, 1e-6);
        EXPECT_EQ(height.suffix(), " %");
        height.setValue(200);
        doc->ensureUpToDate();
        auto text = cast<SPItem>(doc->getObjectById("text"));
        EXPECT_NEAR(Props::read_line_height(text)->value, 2, 1e-6);
        font.setValue(48);
        doc->ensureUpToDate();
        EXPECT_NEAR(Props::read_font_size(text)->value, 48, 1e-4);
        Props::line_height.apply(Props::EditTarget(text), Props::UnitValue{12, SP_CSS_UNIT_PT});
        doc->ensureUpToDate();
        const auto absolute = Props::read_line_height(text).value();
        EXPECT_NEAR(Util::Quantity::convert(absolute.value, sp_style_get_css_unit_string(absolute.unit), "px"), 16, 1e-4);
        double size = 10;
        for (auto unit : {"mm", "pt", "in"}) {
            SCOPED_TRACE(unit);
            font_units.setActiveUnitByAbbr(unit);
            height_units.setActiveUnitByAbbr(unit);
            font.setValue(size);
            height.setValue(size * 2);
            doc->ensureUpToDate();
            EXPECT_EQ(text->style->font_size.unit, SP_CSS_UNIT_PX);
            EXPECT_EQ(text->style->line_height.unit, SP_CSS_UNIT_PX);
            const auto compensation = text->i2doc_affine().descrim();
            const auto expected_font_size = Util::Quantity::convert(size, unit, "px") / compensation;
            const auto expected_line_height = Util::Quantity::convert(size * 2, unit, "px") / compensation;
            EXPECT_NEAR(text->style->font_size.value, expected_font_size, expected_font_size * 1e-5);
            EXPECT_NEAR(text->style->line_height.value, expected_line_height, expected_line_height * 1e-5);
            EXPECT_NEAR(Util::Quantity::convert(Props::read_font_size(text)->value, "px", unit), size, 1e-4);
            EXPECT_NEAR(Util::Quantity::convert(Props::read_line_height(text)->value, "px", unit), size * 2, 1e-4);
            desktop.getSelection()->clear();
            QCoreApplication::processEvents();
            desktop.getSelection()->set(text);
            QCoreApplication::processEvents();
            EXPECT_EQ(font_units.getActiveUnit()->abbr, unit);
            EXPECT_EQ(height_units.getActiveUnit()->abbr, unit);
            EXPECT_NEAR(font.value(), size, 1e-4);
            EXPECT_NEAR(height.value(), size * 2, 1e-4);
            const auto saved = sp_repr_save_buf(doc->getReprDoc());
            auto copy = SPDocument::createNewDocFromMem(saved.raw());
            ASSERT_TRUE(copy);
            auto loaded = cast<SPItem>(copy->getObjectById("text"));
            ASSERT_TRUE(loaded);
            EXPECT_EQ(loaded->style->font_size.unit, SP_CSS_UNIT_PX);
            EXPECT_EQ(loaded->style->line_height.unit, SP_CSS_UNIT_PX);
            ++size;
        }
    }
}

TEST_F(SPItemTest, TextPanelLineHeightUnitChanges) {
    const std::string svg = R"(<text id="text" style="font-size:12px;line-height:150%">Text</text>)";
    for (auto scaled_units : {false, true}) {
        SCOPED_TRACE(scaled_units ? "documentWithScaledUnits" : "documentWithDisplayUnits");
        auto doc = scaled_units ? documentWithScaledUnits(svg) : documentWithDisplayUnits(svg);
        ASSERT_TRUE(doc);
        doc->getObjectById("text")->parent->removeAttribute("transform");
        doc->ensureUpToDate();
        SPDesktop desktop(doc->getNamedView());
        Props::SelectionStateModel model(&desktop);
        desktop.getSelection()->set(cast<SPItem>(doc->getObjectById("text")));
        QCoreApplication::processEvents();
        Props::Editor editor(&desktop, SP_OBJECT_USER_MODIFIED_TAG_1);
        UI::TextPanel panel;
        Props::Binder binder(&model, &editor);
        panel.setDocument(doc.get());
        panel.setDesktop(&desktop);
        panel.bind(binder);
        auto height = panel.findChild<UI::NumberEdit*>("lineHeight");
        ASSERT_TRUE(height);
        const auto trackers = panel.findChildren<UI::UnitTracker*>(QString(), Qt::FindDirectChildrenOnly);
        ASSERT_EQ(trackers.size(), 2);
        auto units = trackers[1];
        auto text = cast<SPItem>(doc->getObjectById("text"));
        // A relative % line-height surfaces in the selector with its own unit and
        // literal value.
        EXPECT_EQ(units->getActiveUnit()->abbr, "%");
        EXPECT_NEAR(height->value(), 150, 1e-5);
        units->setActiveUnitByAbbr("px");
        const auto font_px = model.state().typography.font_size.value().value;
        EXPECT_NEAR(height->value(), font_px * 1.5, 1e-4);
        units->setActiveUnitByAbbr("%");
        EXPECT_NEAR(height->value(), 150, 1e-5);
        auto font = panel.findChild<UI::NumberEdit*>("fontSize");
        ASSERT_TRUE(font);
        trackers[0]->setActiveUnitByAbbr("mm");
        units->setActiveUnitByAbbr("mm");
        // Absolute unit picks rewrite the document in px: 150% of 12px is 18px.
        EXPECT_EQ(text->getRepr()->attribute("style").str(), "font-size:12px;line-height:18px");
        font->setValue(13);
        height->setValue(17);
        doc->ensureUpToDate();
        EXPECT_EQ(text->style->font_size.unit, SP_CSS_UNIT_PX);
        EXPECT_EQ(text->style->line_height.unit, SP_CSS_UNIT_PX);
        const auto compensation = text->i2doc_affine().descrim();
        EXPECT_NEAR(text->style->font_size.value, Util::Quantity::convert(13, "mm", "px") / compensation, 1e-4);
        EXPECT_NEAR(text->style->line_height.value, Util::Quantity::convert(17, "mm", "px") / compensation, 1e-4);
        desktop.getSelection()->clear();
        QCoreApplication::processEvents();
        desktop.getSelection()->set(text);
        QCoreApplication::processEvents();
        EXPECT_EQ(trackers[0]->getActiveUnit()->abbr, "mm");
        EXPECT_EQ(units->getActiveUnit()->abbr, "mm");
        EXPECT_NEAR(font->value(), 13, 1e-4);
        EXPECT_NEAR(height->value(), 17, 1e-4);
        units->setActiveUnitByAbbr("%");
        height->setValue(150);
        doc->ensureUpToDate();
        EXPECT_EQ(text->style->line_height.unit, SP_CSS_UNIT_PERCENT);
        EXPECT_NEAR(text->style->line_height.value, 1.5, 1e-6);
        QCoreApplication::processEvents();
        units->setActiveUnitByAbbr("mm");
        font->setValue(20);
        doc->ensureUpToDate();
        QCoreApplication::processEvents();
        // The stored px value does not scale with the font: 150% of 13mm.
        EXPECT_NEAR(height->value(), 19.5, 1e-4);
        units->setActiveUnitByAbbr("ex");
        EXPECT_NEAR(height->value(), 1.95, 1e-4);
        height->setValue(4);
        doc->ensureUpToDate();
        EXPECT_EQ(text->style->line_height.unit, SP_CSS_UNIT_EX);
        EXPECT_NEAR(text->style->line_height.value, 4, 1e-6);
        desktop.getSelection()->clear();
        QCoreApplication::processEvents();
        desktop.getSelection()->set(text);
        QCoreApplication::processEvents();
        EXPECT_EQ(units->getActiveUnit()->abbr, "ex");
        EXPECT_NEAR(height->value(), 4, 1e-4);
        // The "lines" pseudo-unit stores a bare multiplier (unitless): 4ex -> 2 lines.
        units->setActiveUnitByAbbr("lines");
        EXPECT_NEAR(height->value(), 2, 1e-4);
        doc->ensureUpToDate();
        EXPECT_EQ(text->style->line_height.unit, SP_CSS_UNIT_NONE);
        EXPECT_NEAR(text->style->line_height.value, 2, 1e-6);
        height->setValue(3);
        doc->ensureUpToDate();
        EXPECT_EQ(text->style->line_height.unit, SP_CSS_UNIT_NONE);
        EXPECT_NEAR(text->style->line_height.value, 3, 1e-6);
        desktop.getSelection()->clear();
        QCoreApplication::processEvents();
        desktop.getSelection()->set(text);
        QCoreApplication::processEvents();
        EXPECT_EQ(units->getActiveUnit()->abbr, "lines");
        EXPECT_NEAR(height->value(), 3, 1e-4);
    }
}


// A unitless line-height surfaces through the "lines" pseudo-unit, converts
// through the font size for absolute and percent picks, and stays unitless
// across re-selection.
TEST_F(SPItemTest, TextPanelLineHeightUnitless)
{
    const std::string svg = R"(<text id="text" style="font-size:12px;line-height:1.5">Text</text>)";
    for (auto scaled_units : {false, true}) {
        SCOPED_TRACE(scaled_units ? "documentWithScaledUnits" : "documentWithDisplayUnits");
        auto doc = scaled_units ? documentWithScaledUnits(svg) : documentWithDisplayUnits(svg);
        ASSERT_TRUE(doc);
        doc->getObjectById("text")->parent->removeAttribute("transform");
        doc->ensureUpToDate();
        SPDesktop desktop(doc->getNamedView());
        Props::SelectionStateModel model(&desktop);
        desktop.getSelection()->set(cast<SPItem>(doc->getObjectById("text")));
        QCoreApplication::processEvents();
        Props::Editor editor(&desktop, SP_OBJECT_USER_MODIFIED_TAG_1);
        UI::TextPanel panel;
        Props::Binder binder(&model, &editor);
        panel.setDocument(doc.get());
        panel.setDesktop(&desktop);
        panel.bind(binder);
        auto height = panel.findChild<UI::NumberEdit*>("lineHeight");
        ASSERT_TRUE(height);
        const auto trackers = panel.findChildren<UI::UnitTracker*>(QString(), Qt::FindDirectChildrenOnly);
        ASSERT_EQ(trackers.size(), 2);
        auto units = trackers[1];
        auto text = cast<SPItem>(doc->getObjectById("text"));

        EXPECT_EQ(units->getActiveUnit()->abbr, "lines");
        EXPECT_NEAR(height->value(), 1.5, 1e-5);
        // Absolute picks convert through the transformed on-screen font size and store px.
        const auto font_px = model.state().typography.font_size.value().value;
        units->setActiveUnitByAbbr("px");
        EXPECT_NEAR(height->value(), font_px * 1.5, 1e-4);
        doc->ensureUpToDate();
        EXPECT_EQ(text->style->line_height.unit, SP_CSS_UNIT_PX);
        // A percent pick stores the fraction: 18px is 150% of the 12px font.
        units->setActiveUnitByAbbr("%");
        EXPECT_NEAR(height->value(), 150, 1e-4);
        doc->ensureUpToDate();
        EXPECT_EQ(text->style->line_height.unit, SP_CSS_UNIT_PERCENT);
        EXPECT_NEAR(text->style->line_height.value, 1.5, 1e-6);
        // Back to unitless.
        units->setActiveUnitByAbbr("lines");
        EXPECT_NEAR(height->value(), 1.5, 1e-4);
        height->setValue(2.5);
        doc->ensureUpToDate();
        EXPECT_EQ(text->style->line_height.unit, SP_CSS_UNIT_NONE);
        EXPECT_NEAR(text->style->line_height.value, 2.5, 1e-6);
        desktop.getSelection()->clear();
        QCoreApplication::processEvents();
        desktop.getSelection()->set(text);
        QCoreApplication::processEvents();
        EXPECT_EQ(units->getActiveUnit()->abbr, "lines");
        EXPECT_NEAR(height->value(), 2.5, 1e-4);
    }
}


TEST_F(SPItemTest, getClipPathVector) {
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
    ASSERT_EQ(
        sp_svg_write_path(*pathv4),
        "M 13.16601563,13.16601563 V 40.83789062 H 40.83789062 V 13.16601563 Z");
}

namespace {

class StrokeTransformDrawing {
public:
    explicit StrokeTransformDrawing(
        const std::string& contents,
        const std::string& attributes = "width='256' height='256'")
        : document(
              SPDocument::createNewDocFromMem(
                  "<svg xmlns='http://www.w3.org/2000/svg' " + attributes + ">" + contents +
                  "</svg>")) {
        document->ensureUpToDate();
        key = SPItem::display_key_new(1);
        drawing.setRoot(document->getRoot()->invoke_show(drawing, key, SP_ITEM_SHOW_DISPLAY));
    }

    ~StrokeTransformDrawing() { document->getRoot()->invoke_hide(key); }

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

} // namespace

TEST_F(SPItemTest, IndependentStrokeTransformMatchesResizedGeometry) {
    for (const auto order : {"normal", "stroke fill"}) {
        SCOPED_TRACE(order);
        const auto style = std::string("fill='#00ff00' stroke='#000000' stroke-width='4' ") +
                           "stroke-dasharray='8 4' style='paint-order:" + order + "'";
        StrokeTransformDrawing preview(
            "<g transform='translate(40 10) rotate(10)'>"
            "<path id='shape' d='M20 20H60V60H20Z' " +
            style + "/></g>");
        StrokeTransformDrawing reference(
            "<g transform='translate(40 10) rotate(10)'>"
            "<path d='M10 30H30V90H10Z' " +
            style + "/></g>");
        auto node = preview.node("shape");
        node->setTransform(Geom::Scale(0.5, 1.5));
        node->setStrokeTransform(Geom::identity());
        EXPECT_EQ(preview.render(), reference.render());
        EXPECT_EQ(preview.render(Geom::Scale(2)), reference.render(Geom::Scale(2)));
        auto item = cast<SPItem>(preview.document->getObjectById("shape"));
        EXPECT_EQ(item->transform, Geom::identity());
        EXPECT_STREQ(item->getAttribute("d").data(), "M20 20H60V60H20Z");
    }
}

TEST_F(SPItemTest, IndependentStrokeTransformPropagatesAndClears) {
    StrokeTransformDrawing preview(
        "<g id='group'><rect id='shape' x='20' y='20' width='40' height='40' "
        "fill='none' stroke='#000000' stroke-width='4'/></g>");
    StrokeTransformDrawing reference(
        "<rect x='10' y='30' width='20' height='60' "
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
    StrokeTransformDrawing preview(
        "<rect id='shape' x='20' y='20' width='40' height='40' "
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
    StrokeTransformDrawing preview(
        "<rect id='shape' x='20' y='20' width='40' height='40' "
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
    StrokeTransformDrawing preview(
        "<rect id='shape' x='20' y='20' width='40' height='40' "
        "fill='none' stroke='#000000' stroke-width='4' "
        "vector-effect='non-scaling-stroke'/>");
    auto node = preview.node("shape");
    node->setTransform(Geom::Scale(0.5, 1.5));
    const auto transformed = preview.render(Geom::Scale(2));
    node->setStrokeTransform(Geom::identity());
    EXPECT_EQ(preview.render(Geom::Scale(2)), transformed);
}

TEST_F(SPItemTest, IndependentStrokeTransformAppliesToText) {
    StrokeTransformDrawing preview(
        "<text id='shape' x='20' y='40' font-size='20' "
        "fill='none' stroke='#000000' stroke-width='2'>Test</text>");
    StrokeTransformDrawing reference(
        "<text x='40' y='80' font-size='40' "
        "fill='none' stroke='#000000' stroke-width='2'>Test</text>");
    auto node = preview.node("shape");
    node->setTransform(Geom::Scale(2));
    node->setStrokeTransform(Geom::identity());
    EXPECT_EQ(preview.render(), reference.render());
}

TEST_F(SPItemTest, CurveTransformMatchesEvaluatedGeometry) {
    for (const auto order : {"normal", "stroke fill"}) {
        SCOPED_TRACE(order);
        const auto style = std::string("fill='#00ff00' stroke='#000000' stroke-width='4' ") +
                           "stroke-dasharray='8 4' style='paint-order:" + order + "'";
        StrokeTransformDrawing preview(
            "<g transform='translate(40 10) rotate(10)'>"
            "<path id='shape' d='M20 20H60V60H20Z' " +
            style + "/></g>");
        StrokeTransformDrawing reference(
            "<g transform='translate(40 10) rotate(10)'>"
            "<path d='M10 30H30V90H10Z' " +
            style + "/></g>");
        auto node = cast<DrawingShape>(preview.node("shape"));
        node->setCurveTransform(Geom::Scale(0.5, 1.5));
        EXPECT_EQ(preview.render(), reference.render());
        EXPECT_EQ(preview.render(Geom::Scale(2)), reference.render(Geom::Scale(2)));
        node->setCurveTransform(std::nullopt);
        StrokeTransformDrawing original(
            "<g transform='translate(40 10) rotate(10)'>"
            "<path d='M20 20H60V60H20Z' " +
            style + "/></g>");
        EXPECT_EQ(preview.render(), original.render());
    }
}

TEST_F(SPItemTest, StrokeScaleMatchesScaledStrokeGeometry) {
    const auto style = "fill='none' stroke='#000000' stroke-width='4' stroke-dasharray='8 4'";
    StrokeTransformDrawing preview(
        "<path id='shape' d='M20 20H60V60H20Z' " + std::string(style) + "/>");
    StrokeTransformDrawing reference(
        "<path d='M40 40H120V120H40Z' fill='none' stroke='#000000' "
        "stroke-width='8' stroke-dasharray='16 8'/>");
    auto node = cast<DrawingShape>(preview.node("shape"));
    node->setCurveTransform(Geom::Scale(2));
    node->setStrokeScale(2.0);
    EXPECT_EQ(preview.render(), reference.render());
    preview.render();
    ASSERT_TRUE(node->bbox());
    EXPECT_LE(node->bbox()->left(), 36);
    EXPECT_GE(node->bbox()->right(), 124);
    EXPECT_EQ(node->pick(Geom::Point(60, 37), 0, {}, DrawingItem::PICK_NORMAL), node);
    EXPECT_EQ(node->pick(Geom::Point(60, 32), 0, {}, DrawingItem::PICK_NORMAL), nullptr);
}

TEST_F(SPItemTest, PreviewMatchesCommittedRectResize) {
    for (const bool scale_stroke : {true, false}) {
        SCOPED_TRACE(scale_stroke);
        StrokeTransformDrawing preview(
            "<rect id='shape' x='20' y='20' width='40' height='40' "
            "fill='#00ff00' stroke='#000000' stroke-width='4'/>");
        StrokeTransformDrawing reference(
            scale_stroke ? "<rect x='40' y='40' width='80' height='80' fill='#00ff00' "
                           "stroke='#000000' stroke-width='8'/>"
                         : "<rect x='40' y='40' width='80' height='80' fill='#00ff00' "
                           "stroke='#000000' stroke-width='4'/>");
        auto item = cast<SPItem>(preview.document->getObjectById("shape"));
        auto options = TransformOptions::fromPreferences();
        options.scale_stroke = scale_stroke;
        item->previewTransform(item->i2dt_affine() * Geom::Scale(2), options);
        EXPECT_EQ(preview.render(), reference.render());
        auto node = cast<DrawingShape>(preview.node("shape"));
        EXPECT_EQ(node->ctm(), Geom::identity());
        EXPECT_EQ(node->strokeCtm(), Geom::identity());
    }
}

TEST_F(SPItemTest, PreviewKeepsRoundedCorners) {
    StrokeTransformDrawing preview(
        "<rect id='shape' x='20' y='20' width='40' height='40' rx='10' "
        "fill='#00ff00'/>");
    StrokeTransformDrawing reference(
        "<rect x='40' y='40' width='80' height='80' rx='10' "
        "fill='#00ff00'/>");
    auto item = cast<SPItem>(preview.document->getObjectById("shape"));
    auto options = TransformOptions::fromPreferences();
    options.scale_rect_corners = false;
    item->previewTransform(item->i2dt_affine() * Geom::Scale(2), options);
    EXPECT_EQ(preview.render(), reference.render());
    item->clearTransformPreview();
    StrokeTransformDrawing original(
        "<rect x='20' y='20' width='40' height='40' rx='10' fill='#00ff00'/>");
    EXPECT_EQ(preview.render(), original.render());
}

TEST_F(SPItemTest, PreviewMovesMarkersWithTransformedCurve) {
    const std::string defs =
        "<defs><marker id='m' markerWidth='6' markerHeight='6' refX='3' refY='3' "
        "markerUnits='strokeWidth' orient='auto'>"
        "<circle cx='3' cy='3' r='2' fill='#ff0000'/></marker></defs>";
    const std::string style =
        "fill='none' stroke='#000000' stroke-width='2' "
        "marker-start='url(#m)' marker-mid='url(#m)' marker-end='url(#m)'";
    StrokeTransformDrawing preview(
        defs + "<path id='shape' d='M20 60 L60 60 L60 20' " + style + "/>");
    StrokeTransformDrawing reference(
        defs + "<path d='M40 120 L120 120 L120 40' " + style + "/>");
    auto item = cast<SPItem>(preview.document->getObjectById("shape"));
    auto options = TransformOptions::fromPreferences();
    options.scale_stroke = false;
    item->previewTransform(item->i2dt_affine() * Geom::Scale(2), options);
    EXPECT_EQ(preview.render(), reference.render());
    item->clearTransformPreview();
    StrokeTransformDrawing original(defs + "<path d='M20 60 L60 60 L60 20' " + style + "/>");
    EXPECT_EQ(preview.render(), original.render());
}

TEST_F(SPItemTest, PreviewTransformsGradientFill) {
    const std::string obb_grad = "<defs><linearGradient id='g' x1='0' y1='0' x2='1' y2='0'>"
                                 "<stop offset='0' stop-color='#ff0000'/><stop offset='1' "
                                 "stop-color='#0000ff'/></linearGradient></defs>";
    const std::string us_grad = "<defs><linearGradient id='g' gradientUnits='userSpaceOnUse' "
                                "x1='20' y1='0' x2='60' y2='0'>"
                                "<stop offset='0' stop-color='#ff0000'/><stop offset='1' "
                                "stop-color='#0000ff'/></linearGradient></defs>";
    const std::string us_grad_scaled =
        "<defs><linearGradient id='g' gradientUnits='userSpaceOnUse' x1='40' y1='0' x2='120' "
        "y2='0'>"
        "<stop offset='0' stop-color='#ff0000'/><stop offset='1' "
        "stop-color='#0000ff'/></linearGradient></defs>";
    const auto rect = "<rect id='shape' x='20' y='20' width='40' height='40' fill='url(#g)'/>";
    const auto scaled = "<rect x='40' y='40' width='80' height='80' fill='url(#g)'/>";

    // objectBoundingBox gradients follow the evaluated bbox.
    {
        SCOPED_TRACE("obb-fixed");
        StrokeTransformDrawing preview(obb_grad + rect);
        StrokeTransformDrawing reference(us_grad + scaled);
        auto item = cast<SPItem>(preview.document->getObjectById("shape"));
        auto options = TransformOptions::fromPreferences();
        options.transform_gradient = false;
        item->previewTransform(item->i2dt_affine() * Geom::Scale(2), options);
        EXPECT_EQ(preview.render(), reference.render());
    }
    // userSpaceOnUse gradient kept fixed when gradient transformation is off.
    {
        SCOPED_TRACE("userspace-fixed");
        StrokeTransformDrawing preview(us_grad + rect);
        StrokeTransformDrawing reference(us_grad + scaled);
        auto item = cast<SPItem>(preview.document->getObjectById("shape"));
        auto options = TransformOptions::fromPreferences();
        options.transform_gradient = false;
        item->previewTransform(item->i2dt_affine() * Geom::Scale(2), options);
        EXPECT_EQ(preview.render(), reference.render());
    }
    // userSpaceOnUse gradient transformed with the item.
    {
        SCOPED_TRACE("userspace-transform");
        StrokeTransformDrawing preview(us_grad + rect);
        StrokeTransformDrawing reference(us_grad_scaled + scaled);
        auto item = cast<SPItem>(preview.document->getObjectById("shape"));
        auto options = TransformOptions::fromPreferences();
        options.transform_gradient = true;
        item->previewTransform(item->i2dt_affine() * Geom::Scale(2), options);
        EXPECT_EQ(preview.render(), reference.render());
        item->clearTransformPreview();
        StrokeTransformDrawing original(us_grad + rect);
        EXPECT_EQ(preview.render(), original.render());
    }
}

TEST_F(SPItemTest, PreviewEvaluatesImagePlacement) {
    const std::string uri =
        "data:image/"
        "png;base64,iVBORw0KGgoAAAANSUhEUgAAAAQAAAACCAIAAADwyuo0AAAAE0lEQVR4nGP4z8AAR"
        "GDiPwMyBwBnsgf5Q2OaZwAAAABJRU5ErkJggg==";
    const auto image = "<image xmlns:xlink='http://www.w3.org/1999/xlink' xlink:href='" + uri +
                       "' preserveAspectRatio='xMidYMid meet' ";
    StrokeTransformDrawing preview(
        image + "id='shape' x='20' y='20' width='40' height='40'/>");
    StrokeTransformDrawing reference(image + "x='30' y='40' width='60' height='80'/>");
    StrokeTransformDrawing original(image + "x='20' y='20' width='40' height='40'/>");
    auto item = cast<SPItem>(preview.document->getObjectById("shape"));
    item->previewTransform(
        item->i2dt_affine() * Geom::Scale(1.5, 2), TransformOptions::fromPreferences());
    EXPECT_EQ(preview.render(), reference.render());
    item->clearTransformPreview();
    EXPECT_EQ(preview.render(), original.render());
}

TEST_F(SPItemTest, PreviewCompensatesStrokesInScaledGroup) {
    const std::string style =
        "fill='none' stroke='#000000' stroke-width='4' stroke-dasharray='8 4'";
    StrokeTransformDrawing preview(
        "<g id='grp'><rect x='20' y='20' width='40' height='40' " + style + "/></g>");
    const double compensated = 4.0 / std::sqrt(2.0);
    StrokeTransformDrawing reference(
        "<g transform='scale(2 1)'><rect x='20' y='20' width='40' height='40' fill='none' "
        "stroke='#000000' stroke-width='" +
        std::to_string(compensated) + "' stroke-dasharray='" +
        std::to_string(compensated * 2) + " " + std::to_string(compensated) + "'/></g>");
    auto item = cast<SPItem>(preview.document->getObjectById("grp"));
    auto options = TransformOptions::fromPreferences();
    options.scale_stroke = false;
    item->previewTransform(item->i2dt_affine() * Geom::Scale(2, 1), options);
    EXPECT_EQ(preview.render(), reference.render());
    item->clearTransformPreview();
    StrokeTransformDrawing original(
        "<g><rect x='20' y='20' width='40' height='40' " + style + "/></g>");
    EXPECT_EQ(preview.render(), original.render());
}

TEST_F(SPItemTest, StrokeAwareScalingEnforcesMinimumTargetDimensions) {
    const Geom::Rect visual(Geom::Point(10, 20), Geom::Point(70, 80));
    const Geom::Rect geometric(Geom::Point(12, 22), Geom::Point(68, 78));
    const Geom::Point target_min(30, 40);
    for (const auto target_max :
         {Geom::Point(30, 100), Geom::Point(90, 40), Geom::Point(30, 40), Geom::Point(30, -20),
          Geom::Point(-30, 40), Geom::Point(30.001, 100), Geom::Point(29.999, 100)}) {
        const auto delta = target_max - target_min;
        const Geom::Point limited_max =
            target_min + Geom::Point(
                             std::copysign(std::max(std::abs(delta[0]), 0.01), delta[0]),
                             std::copysign(std::max(std::abs(delta[1]), 0.01), delta[1]));
        for (const bool scale_stroke : {false, true}) {
            for (const bool preserve : {false, true}) {
                const auto uniform = get_scale_transform_for_uniform_stroke(
                    visual, 4, 4, scale_stroke, preserve, target_min[0], target_min[1],
                    target_max[0], target_max[1]);
                const auto variable = get_scale_transform_for_variable_stroke(
                    visual, geometric, scale_stroke, preserve, target_min[0], target_min[1],
                    target_max[0], target_max[1]);
                for (const auto& affine : {uniform, variable}) {
                    EXPECT_TRUE(Geom::are_near(visual.min() * affine, target_min, 1e-12));
                    EXPECT_TRUE(Geom::are_near(visual.max() * affine, limited_max, 1e-12));
                    EXPECT_FALSE(affine.isSingular(1e-18));
                }
            }
        }
    }
}

TEST_F(SPItemTest, MinimumResizeRemainsSelectableAfterCommit) {
    for (const auto geometry :
         {"<rect id='shape' x='20' y='20' width='40' height='40'/>",
          "<path id='shape' d='M20 20H60V60H20Z'/>"}) {
        SCOPED_TRACE(geometry);
        StrokeTransformDrawing preview(
            std::string("<g fill='red' stroke='black' stroke-width='4'>") + geometry + "</g>");
        auto item = cast<SPItem>(preview.document->getObjectById("shape"));
        const auto original = preview.render();
        auto options = TransformOptions::fromPreferences();
        options.preserve_transform = false;
        options.scale_stroke = false;
        item->previewTransform(Geom::Scale(0.25, 1), options);
        preview.render();
        const auto collapsed = get_scale_transform_for_uniform_stroke(
            Geom::Rect(Geom::Point(20, 20), Geom::Point(60, 60)), 0, 0, true, false, 20, 20,
            20, 60);
        EXPECT_TRUE(
            Geom::are_near(Geom::Point(20, 20) * collapsed, Geom::Point(20, 20), 1e-12));
        EXPECT_TRUE(
            Geom::are_near(Geom::Point(60, 60) * collapsed, Geom::Point(20.01, 60), 1e-12));
        item->previewTransform(collapsed, options);
        const auto resized = preview.render();
        item->clearTransformPreview();
        EXPECT_EQ(preview.render(), original);
        item->doWriteTransform(collapsed, options);
        preview.document->ensureUpToDate();
        EXPECT_EQ(preview.render(), resized);
        const auto bounds = item->geometricBounds();
        ASSERT_TRUE(bounds);
        EXPECT_NEAR(bounds->width(), 0.01, 1e-8);
        auto node = preview.node("shape");
        EXPECT_EQ(node->pick(Geom::Point(20.005, 40), 0, {}, DrawingItem::PICK_NORMAL), node);
    }
}

TEST_F(SPItemTest, PreviewScalesClonesWithoutCompensation) {
    for (const bool grouped : {false, true}) {
        SCOPED_TRACE(grouped);
        const std::string shape =
            "<rect id='rect' x='20' y='20' width='40' height='40' rx='10' fill='url(#paint)' "
            "stroke='#000000' stroke-width='4' stroke-dasharray='8 4'/>";
        const std::string contents =
            "<defs><linearGradient id='paint'><stop stop-color='red'/>"
            "<stop offset='1' stop-color='blue'/></linearGradient>" +
            (grouped ? "<g id='source'>" + shape +
                           "<circle cx='80' cy='40' r='12' fill='url(#paint)'/></g>"
                     : shape) +
            "</defs>";
        const std::string source = grouped ? "#source" : "#rect";
        const std::string clone =
            "<use xmlns:xlink='http://www.w3.org/1999/xlink' xlink:href='" + source + "' ";
        StrokeTransformDrawing preview(contents + clone + "id='clone'/>");
        StrokeTransformDrawing reference(contents + clone + "transform='scale(2 1)'/>");
        const auto original = preview.render();
        auto item = cast<SPItem>(preview.document->getObjectById("clone"));
        auto options = TransformOptions::fromPreferences();
        options.scale_stroke = false;
        options.scale_rect_corners = false;
        options.transform_gradient = false;
        options.transform_pattern = false;
        options.transform_hatch = false;
        item->previewTransform(Geom::Scale(2, 1), options);
        EXPECT_EQ(preview.render(), reference.render());
        item->clearTransformPreview();
        EXPECT_EQ(preview.render(), original);
    }
}

TEST_F(SPItemTest, PreviewKeepsRoundedCornersInScaledGroup) {
    StrokeTransformDrawing preview(
        "<g id='grp'><rect x='20' y='20' width='40' height='40' rx='10' fill='#00ff00'/></g>");
    StrokeTransformDrawing reference(
        "<g transform='scale(2 1)'><rect x='20' y='20' width='40' height='40' rx='5' ry='10' "
        "fill='#00ff00'/></g>");
    auto item = cast<SPItem>(preview.document->getObjectById("grp"));
    auto options = TransformOptions::fromPreferences();
    options.scale_rect_corners = false;
    item->previewTransform(item->i2dt_affine() * Geom::Scale(2, 1), options);
    EXPECT_EQ(preview.render(), reference.render());
    item->clearTransformPreview();
    StrokeTransformDrawing original(
        "<g><rect x='20' y='20' width='40' height='40' rx='10' fill='#00ff00'/></g>");
    EXPECT_EQ(preview.render(), original.render());
}

class TransformPlanTest : public SPItemTest {
protected:
    void SetUp() override {
        SPItemTest::SetUp();
        bbox_type = Preferences::get()->getInt("/tools/bounding_box", 0);
        preserve = Preferences::get()->getBool("/options/preservetransform/value", false);
        scale_stroke = Preferences::get()->getBool("/options/transform/stroke", true);
        Preferences::get()->setBool("/options/preservetransform/value", false);
    }

    void TearDown() override {
        Preferences::get()->setInt("/tools/bounding_box", bbox_type);
        Preferences::get()->setBool("/options/preservetransform/value", preserve);
        Preferences::get()->setBool("/options/transform/stroke", scale_stroke);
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

    int bbox_type;
    bool preserve;
    bool scale_stroke;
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
        "inkscape:vp_z='-424.14385 : 483.39662 : 1' inkscape:persp3d-origin='-529.14385 : "
        "433.89662 : 1'/>"
        "</defs><g id='item' sodipodi:type='inkscape:box3d' "
        "inkscape:perspectiveID='#perspective' "
        "inkscape:corner0='-0.95198052 : 0.063537471 : 0 : 1' "
        "inkscape:corner7='-0.93345782 : 0.056052584 : 0.25 : 1'/>",
        "<polygon id='item' points='20,20 60,20 60,60'/>",
        "<polyline id='item' points='20,20 60,20 60,60'/>",
        "<defs><rect id='original' width='40' height='40'/></defs><use id='item' "
        "xlink:href='#original'/>",
        "<flowRoot id='item' font-size='20'><flowRegion><rect width='100' "
        "height='100'/></flowRegion>"
        "<flowPara>Test</flowPara></flowRoot>",
        "<path id='item' sodipodi:type='star' sodipodi:sides='5' sodipodi:cx='40' "
        "sodipodi:cy='40' "
        "sodipodi:r1='20' sodipodi:r2='10' sodipodi:arg1='0' sodipodi:arg2='0.62831853'/>",
        "<path id='item' sodipodi:type='spiral' sodipodi:cx='40' sodipodi:cy='40' "
        "sodipodi:expansion='1' sodipodi:revolution='3' sodipodi:radius='20' "
        "sodipodi:argument='0' "
        "sodipodi:t0='0'/>"};
    const std::vector<Geom::Affine> transforms{
        Geom::Scale(0.5, 1.5),
        Geom::Scale(2),
        Geom::Translate(5, 8),
        Geom::Rotate(0.3),
        Geom::Scale(-0.5, 1.5),
        Geom::Scale(0, 1.5),
        Geom::Affine(1, 0.3, 0.4, 1, 5, 8),
        Geom::Affine(1, 1e-7, 0, 1, 0, 0)};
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
        return cast<SPItem>(document->getObjectById(id))
            ->planTransform(Geom::Scale(0.5))
            .stroke;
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
    const auto item = [&](const char* id) {
        return cast<SPItem>(document->getObjectById(id));
    };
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
        "<defs><inkscape:path-effect id='effect' effect='spiro' is_visible='true' "
        "lpeversion='1'/></defs>"
        "<path id='item' d='M0 0L40 0L40 40' inkscape:original-d='M0 0L40 0L40 40' "
        "inkscape:path-effect='#effect'/>");
    auto item = cast<SPItem>(document->getObjectById("item"));
    EXPECT_FALSE(item->planTransform(Geom::Scale(0.5)).embeds());
    item->setAttribute("inkscape:path-effect", nullptr);
    document->ensureUpToDate();
    EXPECT_TRUE(item->planTransform(Geom::Scale(0.5)).embeds());
}

TEST_F(TransformPlanTest, ExistingTransformIsIncludedInThePlan) {
    auto document = makeDocument(
        "<rect id='item' x='20' y='20' width='40' height='40' transform='rotate(30)'/>");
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

TEST_F(TransformPlanTest, CreationFinalizationBakesStoredTransformAndWritesStrokeWidth) {
    auto document = makeDocument(
        "<rect id='item' width='40' height='40' transform='scale(2 3)' "
        "style='fill:none;stroke:black'/>");
    auto item = cast<SPItem>(document->getObjectById("item"));
    ASSERT_FALSE(item->style->stroke_width.set);
    item->updateRepr();
    const auto plan = item->planTransform(item->transform);
    EXPECT_TRUE(plan.embeds());
    item->doWriteTransform(plan);
    EXPECT_EQ(item->transform, Geom::identity());
    EXPECT_STREQ(item->getAttribute("width").data(), "80");
    EXPECT_TRUE(item->style->stroke_width.set);
    ASSERT_NE(item->getAttribute("style"), nullptr);
    EXPECT_NE(item->getAttribute("style").str().find("stroke-width:"), std::string::npos);
    EXPECT_NEAR(item->style->stroke_width.computed, std::sqrt(6), 1e-5);
}

TEST_F(TransformPlanTest, TranslationDoesNotAbsorbExistingScaleOrChangeStroke) {
    auto prefs = Preferences::get();
    for (const bool enabled : {false, true}) {
        prefs->setBool("/options/transform/stroke", enabled);
        for (const auto paint : {"black", "none"}) {
            auto document = makeDocument(
                "<rect id='item' width='40' height='40' transform='scale(2 3)' fill='none' "
                "stroke='" +
                std::string(paint) +
                "' stroke-width='4' stroke-dasharray='8 4' stroke-dashoffset='2'/>");
            auto item = cast<SPItem>(document->getObjectById("item"));
            const Geom::Affine target = item->transform * Geom::Translate(5, 8);
            const auto plan = item->planTransform(target);
            EXPECT_FALSE(plan.embeds());
            item->set_item_transform(target);
            item->doWriteTransform(plan);
            EXPECT_TRUE(Geom::are_near(item->transform, target, 1e-9));
            EXPECT_STREQ(item->getAttribute("width").data(), "40");
            EXPECT_DOUBLE_EQ(item->style->stroke_width.computed, 4);
            ASSERT_EQ(item->style->stroke_dasharray.values.size(), 2u);
            EXPECT_DOUBLE_EQ(item->style->stroke_dasharray.values[0].computed, 8);
            EXPECT_DOUBLE_EQ(item->style->stroke_dasharray.values[1].computed, 4);
            EXPECT_DOUBLE_EQ(item->style->stroke_dashoffset.computed, 2);
        }
    }
}

TEST_F(TransformPlanTest, RepeatedTransformsKeepGeometryIntentWithoutCachingPreferences) {
    Preferences::get()->setBool("/options/transform/stroke", true);
    for (const bool native : {false, true}) {
        auto document = makeDocument(
            "<rect id='shape' width='40' height='40' fill='none' stroke='black' "
            "stroke-width='4' "
            "stroke-dasharray='8 4' stroke-dashoffset='2'/>");
        auto item = cast<SPItem>(document->getObjectById("shape"));
        ObjectSet selection(document.get());
        selection.set(item);
        if (native) {
            selection.scaleRelative(Geom::Point(0, 0), Geom::Scale(2));
        } else {
            selection.applyAffine(Geom::Scale(2));
        }
        selection.reapplyAffine();
        document->ensureUpToDate();
        EXPECT_NEAR(item->geometricBounds()->width(), 160, 1e-5);
        EXPECT_DOUBLE_EQ(item->style->stroke_width.computed, native ? 4 : 16);
        EXPECT_DOUBLE_EQ(item->style->stroke_dasharray.values[0].computed, native ? 8 : 32);
        EXPECT_DOUBLE_EQ(item->style->stroke_dashoffset.computed, native ? 2 : 8);
    }
}

TEST_F(TransformPlanTest, RelativeResizeAndTweakPreserveStrokeAndMinimumSize) {
    Preferences::get()->setBool("/options/transform/stroke", true);
    for (const bool per_item : {false, true}) {
        auto document = makeDocument(
            "<rect id='shape' x='20' y='20' width='40' height='40' fill='none' stroke='black' "
            "stroke-width='4'/>");
        auto item = cast<SPItem>(document->getObjectById("shape"));
        ObjectSet selection(document.get());
        selection.set(item);
        if (per_item) {
            item->scale_rel(Geom::Scale(0, 2));
        } else {
            selection.scaleRelative(Geom::Point(40, 40), Geom::Scale(0, 2));
        }
        document->ensureUpToDate();
        const auto bounds = item->desktopGeometricBounds();
        ASSERT_TRUE(bounds);
        EXPECT_NEAR(bounds->width(), 0.01, 1e-5);
        EXPECT_NEAR(bounds->height(), 80, 1e-5);
        EXPECT_DOUBLE_EQ(item->style->stroke_width.computed, 4);
        if (!per_item) {
            selection.reapplyAffine();
            document->ensureUpToDate();
            const auto repeated = item->desktopGeometricBounds();
            ASSERT_TRUE(repeated);
            EXPECT_NEAR(repeated->width(), 0.01, 1e-5);
            EXPECT_NEAR(repeated->midpoint()[0], 40, 1e-5);
        }
    }
}

TEST_F(TransformPlanTest, AbsoluteAndPasteSizeResizePreserveStroke) {
    Preferences::get()->setBool("/options/transform/stroke", true);
    for (const bool paste : {false, true}) {
        auto document = makeDocument(
            "<rect id='shape' x='20' y='20' width='40' height='40' fill='none' stroke='black' "
            "stroke-width='4'/>");
        auto item = cast<SPItem>(document->getObjectById("shape"));
        ObjectSet selection(document.get());
        selection.set(item);
        if (paste) {
            Preferences::get()->setInt("/tools/bounding_box", 0);
            transform_scale(
                &selection, 88, 66, false, false, TransformOptions::forGeometryTransform());
        } else {
            selection.setScaleAbsolute(10, 98, 20, 86);
        }
        document->ensureUpToDate();
        const auto bounds = selection.visualBounds();
        ASSERT_TRUE(bounds);
        EXPECT_NEAR(bounds->width(), 88, 1e-5);
        EXPECT_NEAR(bounds->height(), 66, 1e-5);
        EXPECT_DOUBLE_EQ(item->style->stroke_width.computed, 4);
    }
}

TEST_F(TransformPlanTest, SelectGeometryPreviewMatchesLiveAndOutlineRelease) {
    Preferences::get()->setBool("/options/transform/stroke", true);
    for (const bool live : {false, true}) {
        StrokeTransformDrawing drawing(
            "<rect id='shape' x='20' y='20' width='40' height='40' fill='none' stroke='black' "
            "stroke-width='4' stroke-dasharray='8 4' stroke-dashoffset='2'/>");
        auto item = cast<SPItem>(drawing.document->getObjectById("shape"));
        ObjectSet selection(drawing.document.get());
        selection.set(item);
        const auto options = TransformOptions::forGeometryTransform();
        const auto visual = selection.visualBounds();
        const auto geometric = selection.geometricBounds();
        ASSERT_TRUE(visual && geometric);
        const auto affine = get_selection_scale_transform(
            selection, *visual, *geometric, options, 10, 20, 98, 86);
        item->previewTransform(affine, options);
        const auto preview = drawing.render();
        item->clearTransformPreview();
        if (live) {
            item->set_i2d_affine(item->i2dt_affine() * affine);
        }
        selection.applyAffine(affine, options, !live);
        drawing.document->ensureUpToDate();
        EXPECT_EQ(drawing.render(), preview);
        EXPECT_DOUBLE_EQ(item->style->stroke_width.computed, 4);
        EXPECT_NEAR(selection.visualBounds()->width(), 88, 1e-5);
        EXPECT_NEAR(selection.visualBounds()->height(), 66, 1e-5);
    }
}

TEST_F(TransformPlanTest, DesktopPreviewUsesParentCoordinatesUnderViewBox) {
    for (const auto id : {"group", "shape"}) {
        for (const bool live : {false, true}) {
            SCOPED_TRACE(id);
            SCOPED_TRACE(live);
            StrokeTransformDrawing drawing(
                "<g transform='translate(7 -3)'>"
                "<g id='group' transform='matrix(6.2166939 0 0 6.2166939 -2685.9738 "
                "-2005.6239)'>"
                "<path id='shape' d='M440 330h40v20h-40z' fill='#616161'/></g></g>",
                "width='548.95361' height='303.17667' viewBox='0 0 215.9 279.4'");
            auto item = cast<SPItem>(drawing.document->getObjectById(id));
            const auto original = item->transform;
            const auto initial = item->i2dt_affine();
            const auto bounds = item->desktopGeometricBounds();
            ASSERT_TRUE(bounds);
            const auto center = bounds->midpoint();
            const Geom::Affine affine =
                Geom::Translate(-center) * Geom::Scale(1.2) * Geom::Translate(center);
            const auto parent = cast<SPItem>(item->parent);
            const auto target = initial * affine * parent->i2dt_affine().inverse();
            const auto before = drawing.render();
            drawing.node(id)->setTransform(target);
            const auto expected = drawing.render();
            ASSERT_TRUE(before != expected);
            item->clearTransformPreview();
            const auto options = TransformOptions::forGeometryTransform();
            item->previewTransform(item_transform_from_desktop(*item, initial), options);
            EXPECT_TRUE(drawing.render() == before);
            item->previewTransform(
                item_transform_from_desktop(*item, initial * affine), options);
            EXPECT_TRUE(drawing.render() == expected);
            EXPECT_EQ(item->transform, original);
            item->clearTransformPreview();
            EXPECT_TRUE(drawing.render() == before);
            ObjectSet selection(drawing.document.get());
            selection.set(item);
            if (live) {
                item->set_i2d_affine(initial * affine);
            }
            selection.applyAffine(affine, options, !live);
            drawing.document->ensureUpToDate();
            EXPECT_TRUE(drawing.render() == expected);
            EXPECT_NEAR(item->desktopGeometricBounds()->width(), bounds->width() * 1.2, 1e-5);
        }
    }
}

TEST_F(TransformPlanTest, PrimitiveSkewPreservesNativeStroke) {
    Preferences::get()->setBool("/options/transform/stroke", true);
    auto document = makeDocument(
        "<path id='shape' d='M20 20H60V60H20Z' stroke='black' stroke-width='4' "
        "stroke-dasharray='8 4'/>");
    auto item = cast<SPItem>(document->getObjectById("shape"));
    ObjectSet selection(document.get());
    selection.set(item);
    selection.skewRelative(Geom::Point(40, 40), 0.3, 0.2);
    document->ensureUpToDate();
    EXPECT_DOUBLE_EQ(item->style->stroke_width.computed, 4);
    EXPECT_DOUBLE_EQ(item->style->stroke_dasharray.values[0].computed, 8);
}

TEST_F(TransformPlanTest, TransformPanelScalePreservesNativeStroke) {
    for (const bool separately : {false, true}) {
        for (const int bbox : {0, 1}) {
            Preferences::get()->setInt("/tools/bounding_box", bbox);
            auto document = makeDocument(
                "<rect id='a' x='20' y='20' width='40' height='40' fill='none' stroke='black' "
                "stroke-width='4' stroke-dasharray='8 4' stroke-dashoffset='2'/>"
                "<rect id='b' x='80' y='20' width='40' height='40' fill='none' stroke='black' "
                "stroke-width='4' stroke-dasharray='8 4' stroke-dashoffset='2'/>");
            Selection selection(document.get());
            auto a = cast<SPItem>(document->getObjectById("a"));
            auto b = cast<SPItem>(document->getObjectById("b"));
            selection.setList(std::vector<SPItem*>{a, b});
            const auto before =
                separately ? a->desktopPreferredBounds() : selection.preferredBounds();
            ASSERT_TRUE(before);
            auto options = TransformOptions::fromPreferences();
            options.scale_stroke = true;
            options.preserve_native_stroke = true;
            transform_scale(&selection, 200, 150, true, separately, options);
            document->ensureUpToDate();
            const auto after =
                separately ? a->desktopPreferredBounds() : selection.preferredBounds();
            ASSERT_TRUE(after);
            EXPECT_NEAR(after->width(), before->width() * 2, 1e-5);
            EXPECT_NEAR(after->height(), before->height() * 1.5, 1e-5);
            for (auto item : {a, b}) {
                EXPECT_DOUBLE_EQ(item->style->stroke_width.computed, 4);
                EXPECT_DOUBLE_EQ(item->style->stroke_dasharray.values[0].computed, 8);
                EXPECT_DOUBLE_EQ(item->style->stroke_dashoffset.computed, 2);
            }
        }
    }
}

TEST_F(TransformPlanTest, TransformPanelMatrixPreservesExplicitReplacement) {
    for (const bool replace : {false, true}) {
        auto document = makeDocument(
            "<rect id='shape' width='40' height='40' stroke='black' stroke-width='4'/>");
        Selection selection(document.get());
        auto item = cast<SPItem>(document->getObjectById("shape"));
        selection.set(item);
        auto options = TransformOptions::fromPreferences();
        options.preserve_native_stroke = true;
        transform_apply_matrix(&selection, Geom::Scale(2), replace, options);
        document->ensureUpToDate();
        EXPECT_DOUBLE_EQ(item->style->stroke_width.computed, 4);
        EXPECT_TRUE(
            Geom::are_near(
                item->transform, replace ? Geom::Affine(Geom::Scale(2)) : Geom::identity(),
                1e-9));
        EXPECT_STREQ(item->getAttribute("width").data(), replace ? "40" : "80");
    }
}

TEST_F(TransformPlanTest, TransformPanelSkewPreservesNativeStroke) {
    for (const bool separately : {false, true}) {
        auto document = makeDocument(
            "<path id='shape' d='M20 20H60V60H20Z' stroke='black' stroke-width='4' "
            "stroke-dasharray='8 4'/>");
        Selection selection(document.get());
        auto item = cast<SPItem>(document->getObjectById("shape"));
        selection.set(item);
        auto options = TransformOptions::fromPreferences();
        options.preserve_native_stroke = true;
        transform_skew(&selection, 10, 5, SkewUnits::Absolute, separately, 1, options);
        document->ensureUpToDate();
        EXPECT_DOUBLE_EQ(item->style->stroke_width.computed, 4);
        EXPECT_DOUBLE_EQ(item->style->stroke_dasharray.values[0].computed, 8);
    }
}

TEST_F(TransformPlanTest, NativeCoordinateResizePreservesStrokeAndPreview) {
    for (const auto geometry :
         {"<rect id='shape' x='20' y='20' width='40' height='40'/>",
          "<ellipse id='shape' cx='40' cy='40' rx='20' ry='10'/>",
          "<line id='shape' x1='20' y1='20' x2='60' y2='60'/>",
          "<path id='shape' d='M20 20H60V60H20Z'/>"}) {
        SCOPED_TRACE(geometry);
        for (const bool scale_stroke : {false, true}) {
            StrokeTransformDrawing drawing(
                std::string(
                    "<g fill='none' stroke='black' stroke-width='4' stroke-dasharray='8 4' ") +
                "stroke-dashoffset='2'>" + geometry + "</g>");
            auto item = cast<SPItem>(drawing.document->getObjectById("shape"));
            ObjectSet selection(drawing.document.get());
            selection.set(item);
            auto options = TransformOptions::fromPreferences();
            options.preserve_transform = false;
            options.scale_stroke = scale_stroke;
            options.preserve_native_stroke = true;
            const Geom::Affine affine = Geom::Scale(2, 1.5);
            const auto plan = item->planTransform(affine, options);
            ASSERT_TRUE(plan.embeds());
            EXPECT_FALSE(plan.options.scale_stroke);
            item->previewTransform(affine, options);
            const auto preview = drawing.render();
            item->clearTransformPreview();
            selection.applyAffine(affine, options);
            drawing.document->ensureUpToDate();
            EXPECT_EQ(drawing.render(), preview);
            EXPECT_NEAR(item->style->stroke_width.computed, 4, 1e-5);
            ASSERT_EQ(item->style->stroke_dasharray.values.size(), 2u);
            EXPECT_NEAR(item->style->stroke_dasharray.values[0].computed, 8, 1e-5);
            EXPECT_NEAR(item->style->stroke_dasharray.values[1].computed, 4, 1e-5);
            EXPECT_NEAR(item->style->stroke_dashoffset.computed, 2, 1e-5);
        }
    }
}

TEST_F(TransformPlanTest, NativeCoordinateResizeAccountsForExistingScale) {
    StrokeTransformDrawing drawing(
        "<rect id='shape' width='40' height='40' transform='scale(2)' fill='none' "
        "stroke='black' stroke-width='4' stroke-dasharray='8 4' stroke-dashoffset='2'/>");
    auto item = cast<SPItem>(drawing.document->getObjectById("shape"));
    ObjectSet selection(drawing.document.get());
    selection.set(item);
    auto options = TransformOptions::fromPreferences();
    options.preserve_transform = false;
    options.preserve_native_stroke = true;
    item->previewTransform(item->transform * Geom::Scale(2), options);
    const auto preview = drawing.render();
    item->clearTransformPreview();
    selection.applyAffine(Geom::Scale(2), options);
    drawing.document->ensureUpToDate();
    EXPECT_EQ(drawing.render(), preview);
    EXPECT_EQ(item->transform, Geom::identity());
    EXPECT_DOUBLE_EQ(item->style->stroke_width.computed, 8);
    EXPECT_DOUBLE_EQ(item->style->stroke_dasharray.values[0].computed, 16);
    EXPECT_DOUBLE_EQ(item->style->stroke_dashoffset.computed, 4);
}

TEST_F(TransformPlanTest, NativeCoordinateResizeDoesNotMaterializeDefaultStrokeWidth) {
    auto document = makeDocument("<rect id='shape' width='40' height='40' stroke='black'/>");
    auto item = cast<SPItem>(document->getObjectById("shape"));
    auto options = TransformOptions::fromPreferences();
    options.preserve_transform = false;
    options.preserve_native_stroke = true;
    ASSERT_FALSE(item->style->stroke_width.set);
    item->doWriteTransform(Geom::Scale(2), options);
    document->ensureUpToDate();
    EXPECT_FALSE(item->style->stroke_width.set);
    EXPECT_DOUBLE_EQ(item->style->stroke_width.computed, 1);
}

TEST_F(TransformPlanTest, NativeStrokePolicyDoesNotOverrideRetainedTransforms) {
    auto document = makeDocument(
        "<polygon id='shape' points='20,20 60,20 40,60' stroke='black' stroke-width='4'/>"
        "<g id='group'><rect width='40' height='40' stroke='black' stroke-width='4'/></g>"
        "<use id='clone' xlink:href='#shape'/>");
    for (const auto id : {"shape", "group", "clone"}) {
        for (const bool scale_stroke : {false, true}) {
            auto options = TransformOptions::fromPreferences();
            options.scale_stroke = scale_stroke;
            options.preserve_native_stroke = true;
            auto item = cast<SPItem>(document->getObjectById(id));
            const auto plan = item->planTransform(Geom::Scale(2), options);
            ASSERT_FALSE(plan.embeds());
            EXPECT_EQ(plan.options.scale_stroke, scale_stroke);
        }
    }
}

TEST_F(TransformPlanTest, TranslationPreviewMatchesSelectionCommit) {
    for (const bool enabled : {false, true}) {
        Preferences::get()->setBool("/options/transform/stroke", enabled);
        for (const bool live : {false, true}) {
            StrokeTransformDrawing drawing(
                "<g transform='translate(30 20) rotate(15)'><rect id='shape' x='10' y='10' "
                "width='40' height='40' "
                "transform='scale(2 1.5)' fill='none' stroke='black' stroke-width='4' "
                "stroke-dasharray='8 4' stroke-dashoffset='2'/></g>");
            auto item = cast<SPItem>(drawing.document->getObjectById("shape"));
            ObjectSet selection(drawing.document.get());
            selection.set(item);
            const auto original = item->i2dt_affine();
            const Geom::Affine move = Geom::Translate(10, 15);
            item->set_i2d_affine(original * move);
            drawing.document->ensureUpToDate();
            const auto preview = drawing.render();
            if (!live) {
                item->set_i2d_affine(original);
            }
            selection.applyAffine(move, !live);
            drawing.document->ensureUpToDate();
            EXPECT_EQ(drawing.render(), preview);
            EXPECT_DOUBLE_EQ(item->style->stroke_width.computed, 4);
            EXPECT_STREQ(item->getAttribute("width").data(), "40");
        }
    }
}

TEST_F(TransformPlanTest, TranslationOfSingularTransformDoesNotTouchStroke) {
    auto document = makeDocument(
        "<rect id='item' width='40' height='40' transform='scale(0 2)' stroke='black' "
        "stroke-width='4'/>");
    auto item = cast<SPItem>(document->getObjectById("item"));
    const Geom::Affine target = item->transform * Geom::Translate(5, 8);
    item->doWriteTransform(target);
    EXPECT_EQ(item->transform, target);
    EXPECT_DOUBLE_EQ(item->style->stroke_width.computed, 4);
    EXPECT_STREQ(item->getAttribute("width").data(), "40");
}

TEST_F(TransformPlanTest, TranslationPreservesExistingStrokeFreeze) {
    auto document = makeDocument(
        "<rect id='item' width='40' height='40' stroke='black' stroke-width='4'/>");
    auto item = cast<SPItem>(document->getObjectById("item"));
    item->freeze_stroke_width_recursive(true);
    item->doWriteTransform(Geom::Translate(5, 8));
    EXPECT_TRUE(item->freeze_stroke_width);
    EXPECT_DOUBLE_EQ(item->style->stroke_width.computed, 4);
}

TEST_F(TransformPlanTest, ExplicitPlanCommitDoesNotReevaluateStrategy) {
    auto document = makeDocument("<rect id='item' width='40' height='40'/>");
    auto item = cast<SPItem>(document->getObjectById("item"));
    const auto plan = item->planTransform(Geom::Scale(0.5));
    ASSERT_TRUE(plan.embeds());
    Preferences::get()->setBool("/options/preservetransform/value", true);
    item->doWriteTransform(plan, nullptr, false);
    EXPECT_EQ(item->transform, Geom::identity());
    EXPECT_STREQ(item->getAttribute("width").data(), "20");
}

TEST_F(TransformPlanTest, ExplicitOptionsOverrideStoragePreferences) {
    auto document = makeDocument("<rect id='item' width='40' height='40'/>");
    auto item = cast<SPItem>(document->getObjectById("item"));
    auto options = TransformOptions::fromPreferences();
    options.preserve_transform = false;
    Preferences::get()->setBool("/options/preservetransform/value", true);
    EXPECT_TRUE(item->planTransform(Geom::Scale(2), options).embeds());
    options.preserve_transform = true;
    Preferences::get()->setBool("/options/preservetransform/value", false);
    EXPECT_FALSE(item->planTransform(Geom::Scale(2), options).embeds());
}

TEST_F(TransformPlanTest, CommitUsesPlannedStrokePolicy) {
    for (const bool scale : {false, true}) {
        auto document = makeDocument(
            "<polygon id='item' points='20,20 60,20 40,60' "
            "style='stroke:black;stroke-width:10'/>");
        auto item = cast<SPItem>(document->getObjectById("item"));
        auto options = TransformOptions::fromPreferences();
        options.scale_stroke = scale;
        const auto plan = item->planTransform(Geom::Scale(2), options);
        ASSERT_FALSE(plan.embeds());
        Preferences::get()->setBool("/options/transform/stroke", !scale);
        item->doWriteTransform(plan);
        document->ensureUpToDate();
        EXPECT_DOUBLE_EQ(item->style->stroke_width.computed, scale ? 10 : 5);
    }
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
        "<flowRoot id='item' font-size='20'><flowRegion><rect width='100' "
        "height='100'/></flowRegion>"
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
    StrokeTransformDrawing preview(
        "<rect id='shape' x='20' y='20' width='40' height='40' fill='#00ff00'/>");
    auto node = preview.node("shape");
    node->setTransform(Geom::Scale(0.5, 1.5));
    const auto transformed = preview.render();
    node->setStrokeTransform(Geom::identity());
    EXPECT_EQ(preview.render(), transformed);
}
