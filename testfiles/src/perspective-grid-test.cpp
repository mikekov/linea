#include "helper/perspective-grid.h"

#include <QAbstractButton>
#include <QButtonGroup>
#include <QComboBox>
#include <cairomm/surface.h>
#include <gtest/gtest.h>

#include "desktop.h"
#include "display/control/canvas-item-buffer.h"
#include "display/control/canvas-item-grid.h"
#include "display/control/canvas-item-group.h"
#include "document-undo.h"
#include "document.h"
#include "grid-chemistry.h"
#include "grid-snapper.h"
#include "inkscape.h"
#include "object/sp-grid.h"
#include "object/sp-namedview.h"
#include "qt/ui/grid-widget.h"
#include "qt/ui/number-edit.h"
#include "qt/ui/unit-tracker.h"
#include "snap-candidate.h"
#include "snapped-line.h"
#include "ui/widget/canvas.h"
#include "util/units.h"
#include "xml/repr.h"

using namespace Linea;

TEST(PerspectiveGridGeometry, Families) {
    PerspectiveGrid grid;
    const auto bounds = Geom::Rect(-600, -600, 600, 600);
    for (int points = 1; points <= 3; ++points) {
        grid.points = points;
        const auto lines = grid.lines(bounds, Geom::Affine(), 5);
        const auto radial = std::count_if(lines.begin(), lines.end(), [](const auto& line) { return line.cutoff > 0; });
        EXPECT_EQ(radial, points * grid.clamped_divisions());
        if (points < 3) {
            EXPECT_GT(lines.size(), radial);
        } else {
            EXPECT_EQ(lines.size(), radial + 1);
        }
    }
}

TEST(PerspectiveGridGeometry, DefinitionTransform) {
    PerspectiveGridDefinition grid;
    grid.angle = M_PI / 4;
    const auto transformed = grid.transformed(Geom::Scale(2, 3) * Geom::Translate(50, 100));
    EXPECT_EQ(transformed.vanishing_points[0], Geom::Point(50, 1300));
    EXPECT_EQ(transformed.vanishing_points[2], Geom::Point(850, -1100));
    EXPECT_NEAR(transformed.angle, std::atan2(3.0, 2.0), 1e-12);
    EXPECT_DOUBLE_EQ(transformed.radius, grid.radius);
    EXPECT_EQ(transformed.angular_divisions, grid.angular_divisions);
}

TEST(PerspectiveGridGeometry, ZoomAwareTermination) {
    PerspectiveGrid grid;
    grid.points = 3;
    const auto bounds = Geom::Rect(-2000, -2000, 2000, 2000);
    for (auto zoom : {0.25, 1.0, 4.0}) {
        const auto lines = grid.lines(bounds, Geom::Scale(zoom), 5);
        ASSERT_FALSE(lines.empty());
        for (const auto& line : lines) {
            if (line.horizon) {
                EXPECT_DOUBLE_EQ(line.cutoff, 0);
                continue;
            }
            EXPECT_DOUBLE_EQ(line.cutoff, grid.termination_radius());
            EXPECT_FALSE(line.accepts(line.origin));
            for (const auto& segment : line.clip(bounds)) {
                EXPECT_TRUE(line.accepts(segment.initialPoint()));
                EXPECT_TRUE(line.accepts(segment.finalPoint()));
                EXPECT_TRUE(line.accepts(segment.pointAt(0.5)));
            }
        }
    }
}

TEST(PerspectiveGridGeometry, ClippedLineHasTwoSeparateBranches) {
    PerspectiveGridLine line{Geom::Point(0, 0), Geom::Point(1, 0), 20};
    const auto segments = line.clip(Geom::Rect(-100, -100, 100, 100));
    ASSERT_EQ(segments.size(), 2);
    EXPECT_DOUBLE_EQ(segments[0].finalPoint().x(), -20);
    EXPECT_DOUBLE_EQ(segments[1].initialPoint().x(), 20);
    EXPECT_TRUE(line.clip(Geom::Rect(-10, -10, 10, 10)).empty());
}

TEST(PerspectiveGridGeometry, InvisibleLinesAndDegenerateTransform) {
    PerspectiveGrid grid;
    const auto bounds = Geom::Rect(-100, -100, 100, 100);
    const auto lines = grid.lines(bounds, Geom::Affine(), 5, false);
    for (const auto& line : lines) {
        EXPECT_DOUBLE_EQ(line.cutoff, 0);
    }
    EXPECT_TRUE(grid.lines(bounds, Geom::Scale(0), 5).empty());
    grid.vanishing_points[1] = grid.vanishing_points[0];
    EXPECT_TRUE(std::isfinite(grid.horizon_direction().x()));
}

TEST(PerspectiveGridGeometry, IntersectionRespectsHiddenPortion) {
    SnappedLine horizontal(Geom::Point(10, 0), 1, SNAPSOURCE_NODE_CUSP, 0, SNAPTARGET_GRID, 10, false,
                           Geom::Point(0, 1), Geom::Point(0, 0));
    SnappedLine vertical(Geom::Point(0, 10), 1, SNAPSOURCE_NODE_CUSP, 0, SNAPTARGET_GRID, 10, false, Geom::Point(1, 0),
                         Geom::Point(0, 0));
    EXPECT_TRUE(std::isfinite(horizontal.intersect(vertical).getSnapDistance()));
    horizontal.validity = [](const auto& point) { return point.length() >= 20; };
    EXPECT_FALSE(std::isfinite(horizontal.intersect(vertical).getSnapDistance()));
    EXPECT_FALSE(std::isfinite(vertical.intersect(horizontal).getSnapDistance()));
}

class PerspectiveGridDocument : public ::testing::Test {
protected:
    static void SetUpTestSuite() { Application::create(false); }
};

TEST_F(PerspectiveGridDocument, SvgRoundTripAndLiveUpdates) {
    const std::string svg = R"(<svg xmlns="http://www.w3.org/2000/svg"
        xmlns:inkscape="http://www.inkscape.org/namespaces/inkscape"
        xmlns:sodipodi="http://sodipodi.sourceforge.net/DTD/sodipodi-0.dtd"
        width="800" height="600" viewBox="0 0 800 600">
        <sodipodi:namedview><inkscape:grid id="perspective" type="perspective"
        perspective-points="3" perspective-vps="-100 200 900 200 400 -800"
        perspective-angle="15" perspective-density="24"
        originx="10" originy="20" spacingx="35" spacingy="35"/></sodipodi:namedview></svg>)";
    auto doc = SPDocument::createNewDocFromMem(svg);
    ASSERT_TRUE(doc);
    auto grid = cast<SPGrid>(doc->getObjectById("perspective"));
    ASSERT_TRUE(grid);
    EXPECT_EQ(grid->getType(), GridType::PERSPECTIVE);
    auto perspective = grid->getPerspective();
    EXPECT_EQ(perspective.points, 3);
    EXPECT_EQ(perspective.vanishing_points[2], Geom::Point(400, -800));
    EXPECT_EQ(perspective.angular_divisions, 24);
    EXPECT_DOUBLE_EQ(perspective.radius, PerspectiveGrid().radius);
    for (int points = 1; points <= 3; ++points) {
        perspective.points = points;
        perspective.vanishing_points[0] = Geom::Point(-150.25, 100.5);
        grid->setPerspective(perspective);
        doc->ensureUpToDate();
        const auto serialized = sp_repr_save_buf(doc->getReprDoc());
        auto copy = SPDocument::createNewDocFromMem(serialized.raw());
        ASSERT_TRUE(copy);
        auto loaded = cast<SPGrid>(copy->getObjectById("perspective"));
        ASSERT_TRUE(loaded);
        EXPECT_EQ(loaded->getType(), GridType::PERSPECTIVE);
        EXPECT_EQ(loaded->getPerspective(), perspective);
        EXPECT_EQ(loaded->getOrigin(), perspective.vanishing_points[0]);
        EXPECT_EQ(loaded->getSpacing(), Geom::Point(35, 35));
    }
    grid->getRepr()->setAttribute("perspective-points", "nan");
    EXPECT_EQ(grid->getPerspective().points, 2);
    grid->getRepr()->setAttribute("perspective-vps", "1 2");
    EXPECT_EQ(grid->getPerspective().vanishing_points, PerspectiveGrid().vanishing_points);
    grid->getRepr()->setAttribute("perspective-radius", "-100");
    EXPECT_DOUBLE_EQ(grid->getPerspective().radius, 4);
}

TEST_F(PerspectiveGridDocument, SavedUnitsSurviveReload) {
    auto doc = SPDocument::createNewDocFromMem(
        "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"800\" height=\"600\"/>");
    ASSERT_TRUE(doc);
    SPGrid::create_new(doc.get(), doc->getNamedView()->getRepr(), GridType::RECTANGULAR);
    auto grid = doc->getNamedView()->grids.front();
    for (auto unit : {"mm", "in", "px"}) {
        grid->setUnit(unit);
        const auto saved = sp_repr_save_buf(doc->getReprDoc());
        auto copy = SPDocument::createNewDocFromMem(saved.raw());
        ASSERT_TRUE(copy);
        ASSERT_FALSE(copy->getNamedView()->grids.empty());
        auto loaded = copy->getNamedView()->grids.front();
        ASSERT_TRUE(loaded->getUnit());
        EXPECT_EQ(loaded->getUnit()->abbr, unit);
    }
}

TEST_F(PerspectiveGridDocument, CanvasRendering) {
    UI::Widget::Canvas canvas;
    auto context = canvas.canvasItemContext();
    auto view = make_canvasitem<CanvasItemGridPerspective>(context->root());
    PerspectiveGrid grid;
    grid.points = 1;
    grid.vanishing_points[0] = Geom::Point(128, 128);
    grid.origin = Geom::Point(-10000, -10000);
    grid.spacing = 10000;
    grid.radius = 32;
    view->set_perspective(grid);
    view->set_major_color(0x000000ff);
    view->set_minor_color(0x000000ff);
    view->set_page_rect(Geom::Rect(20, 20, 236, 236));
    context->root()->update(true);
    auto surface = Cairo::ImageSurface::create(Cairo::Surface::Format::ARGB32, 256, 256);
    auto cr = Cairo::Context::create(surface);
    CanvasItemBuffer buffer{Geom::IntRect(0, 0, 256, 256), 1, cr, false};
    view->render(buffer);
    surface->flush();
    const auto alpha = [&](int x, int y) {
        const auto pixels = reinterpret_cast<const uint32_t*>(surface->get_data() + y * surface->get_stride());
        return pixels[x] >> 24;
    };
    EXPECT_GT(alpha(128, 180), 0);
    EXPECT_EQ(alpha(128, 145), 0);
    EXPECT_GT(alpha(128, 128), 0);
    EXPECT_GT(alpha(200, 128), 0);
    EXPECT_EQ(alpha(128, 250), 0);
}

TEST_F(PerspectiveGridDocument, SnappingRespectsTermination) {
    auto doc =
        SPDocument::createNewDocFromMem("<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"800\" height=\"600\"/>");
    ASSERT_TRUE(doc);
    auto namedview = doc->getNamedView();
    SPGrid::create_new(doc.get(), namedview->getRepr(), GridType::PERSPECTIVE);
    auto grid = namedview->grids.front();
    PerspectiveGrid definition;
    definition.points = 1;
    definition.vanishing_points[0] = Geom::Point(128, 128);
    definition.angular_divisions = 18;
    definition.radius = 32;
    grid->setPerspective(definition);
    grid->setClipToPage(false);
    grid->setSpacing(Geom::Point(10000, 10000));
    SPDesktop desktop(namedview);
    auto& manager = namedview->snap_manager;
    manager.setup(&desktop, false);
    manager.snapprefs.setTargetSnappable(SNAPTARGET_GRID, true);
    manager.snapprefs.setTargetSnappable(SNAPTARGET_NODE_CUSP, true);
    manager.snapprefs.setGridTolerance(4);
    auto snapper = grid->snapper();
    const auto inverse = desktop.d2w().inverse();
    const auto vp = grid->getEffectivePerspective().vanishing_points[0] * desktop.d2w();
    const auto snap = [&](double offset, bool constrained) {
        const auto angle = Geom::rad_from_deg(40);
        const auto point = (vp + offset * Geom::Point(std::cos(angle), std::sin(angle))) * inverse;
        SnapCandidatePoint candidate(point, SNAPSOURCE_NODE_CUSP);
        IntermSnapResults result;
        if (constrained) {
            snapper->constrainedSnap(result, candidate, {}, Snapper::SnapConstraint(point, Geom::Point(1, 0)), nullptr,
                                     nullptr);
        } else {
            snapper->freeSnap(result, candidate, {}, nullptr, nullptr);
        }
        return result;
    };
    EXPECT_FALSE(snap(60, false).grid_lines.empty());
    EXPECT_FALSE(snap(1, false).grid_lines.empty());
    EXPECT_TRUE(snap(17, false).grid_lines.empty());
    EXPECT_FALSE(snap(60, true).points.empty());
    EXPECT_TRUE(snap(17, true).points.empty());
    EXPECT_FALSE(snap(1000, false).grid_lines.empty());
    grid->setClipToPage(true);
    EXPECT_TRUE(snap(1000, false).grid_lines.empty());
    grid->setSnapToVisibleOnly(false);
    EXPECT_FALSE(snap(17, false).grid_lines.empty());
    manager.unSetup();
}

class PerspectiveGridWidgetTest : public PerspectiveGridDocument {
protected:
    void SetUp() override {
        doc = SPDocument::createNewDocFromMem(
            "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"800\" height=\"600\" viewBox=\"0 0 400 300\"/>");
        ASSERT_TRUE(doc);
        auto namedview = doc->getNamedView();
        SPGrid::create_new(doc.get(), namedview->getRepr(), GridType::PERSPECTIVE);
        grid = namedview->grids.front();
        grid->setUnit("mm");
        widget = std::make_unique<Linea::UI::GridWidget>(grid);
        doc->ensureUpToDate();
        DocumentUndo::done(doc.get(), RC_("Undo", "Initialize grid"), "");
        DocumentUndo::clearUndo(doc.get());
    }

    Linea::UI::NumberEdit* number(const char* name) {
        return widget->findChild<Linea::UI::NumberEdit*>(QString::fromUtf8(name));
    }

    QButtonGroup* mode() { return widget->findChild<QButtonGroup*>("perspectiveModeGroup"); }

    std::unique_ptr<SPDocument> doc;
    SPGrid* grid = nullptr;
    std::unique_ptr<Linea::UI::GridWidget> widget;
};

TEST_F(PerspectiveGridWidgetTest, LowLevelSettersDoNotCommitUndo) {
    const auto serial = doc->undoCommitSerial();
    const auto original = grid->getPerspective();
    auto perspective = original;
    perspective.angular_divisions = 24;
    grid->setPerspective(perspective);
    grid->setType(GridType::RECTANGULAR);
    doc->ensureUpToDate();
    EXPECT_EQ(doc->undoCommitSerial(), serial);
    DocumentUndo::done(doc.get(), RC_("Undo", "Edit grid"), "");
    EXPECT_NE(doc->undoCommitSerial(), serial);
    EXPECT_TRUE(DocumentUndo::undo(doc.get()));
    doc->ensureUpToDate();
    EXPECT_EQ(grid->getType(), GridType::PERSPECTIVE);
    EXPECT_EQ(grid->getPerspective(), original);
}

TEST_F(PerspectiveGridWidgetTest, UnchangedCommandsDoNotCommitUndo) {
    const auto serial = doc->undoCommitSerial();
    change_grid_type(grid, grid->getType());
    change_perspective_grid_parameter(grid, PerspectiveGridParameter::ANGULAR_DIVISIONS,
                                      grid->getPerspective().angular_divisions);
    EXPECT_EQ(doc->undoCommitSerial(), serial);
}

TEST_F(PerspectiveGridWidgetTest, OriginTracksFirstVanishingPoint) {
    grid->setOrigin(Geom::Point(123, 456));
    for (int points = 1; points <= 3; ++points) {
        mode()->button(points)->click();
        for (auto name : {"originLabel", "originX", "originY", "alignButton"}) {
            auto control = widget->findChild<QWidget*>(QString::fromUtf8(name));
            ASSERT_TRUE(control);
            EXPECT_TRUE(control->isHidden());
        }
        number("vp1X")->setValue(-25 + points * 10);
        const auto origin = grid->getOrigin();
        EXPECT_EQ(origin, grid->getPerspective().vanishing_points[0]);
        number("vp1Y")->setValue(50 + points);
        EXPECT_NE(grid->getOrigin(), origin);
        const auto effective = grid->getEffectivePerspective();
        EXPECT_DOUBLE_EQ(effective.origin.x(), effective.vanishing_points[0].x());
        EXPECT_DOUBLE_EQ(effective.origin.y(), effective.vanishing_points[0].y());
        EXPECT_EQ(effective.origin, grid->getEffectiveOriginAndSpacing().first);
    }
    const auto origin = grid->getOrigin();
    number("vp1X")->setValue(100);
    EXPECT_NE(grid->getOrigin(), origin);
    EXPECT_TRUE(DocumentUndo::undo(doc.get()));
    doc->ensureUpToDate();
    EXPECT_EQ(grid->getOrigin(), origin);
    EXPECT_TRUE(DocumentUndo::redo(doc.get()));
    doc->ensureUpToDate();
    EXPECT_NE(grid->getOrigin(), origin);
    auto types = widget->findChild<QComboBox*>("gridTypeCombo");
    types->setCurrentIndex(types->findData(static_cast<int>(GridType::RECTANGULAR)));
    EXPECT_FALSE(number("originX")->isHidden());
    EXPECT_FALSE(number("originY")->isHidden());
}

TEST_F(PerspectiveGridWidgetTest, ModeVisibilityAndEnabledState) {
    ASSERT_TRUE(mode());
    ASSERT_TRUE(number("vp3X"));
    EXPECT_EQ(mode()->checkedId(), 2);
    EXPECT_TRUE(mode()->exclusive());
    EXPECT_EQ(mode()->buttons().size(), 3);
    EXPECT_EQ(number("vpRadius"), nullptr);
    EXPECT_EQ(widget->findChild<QWidget*>("vpRadiusLabel"), nullptr);
    mode()->button(2)->click();
    EXPECT_TRUE(mode()->button(2)->isChecked());
    EXPECT_FALSE(number("vp2X")->isHidden());
    EXPECT_TRUE(number("vp3X")->isHidden());
    EXPECT_TRUE(number("horizonAngle")->isHidden());
    mode()->button(1)->click();
    EXPECT_EQ(grid->getPerspective().points, 1);
    EXPECT_TRUE(number("vp2X")->isHidden());
    EXPECT_FALSE(number("horizonAngle")->isHidden());
    mode()->button(3)->click();
    EXPECT_EQ(grid->getPerspective().points, 3);
    EXPECT_TRUE(mode()->button(3)->isChecked());
    EXPECT_FALSE(mode()->button(1)->isChecked());
    EXPECT_FALSE(mode()->button(2)->isChecked());
    EXPECT_TRUE(DocumentUndo::undo(doc.get()));
    doc->ensureUpToDate();
    EXPECT_EQ(mode()->checkedId(), 1);
    EXPECT_TRUE(DocumentUndo::redo(doc.get()));
    doc->ensureUpToDate();
    EXPECT_EQ(mode()->checkedId(), 3);
    EXPECT_FALSE(number("vp3X")->isHidden());
    EXPECT_TRUE(number("horizonAngle")->isHidden());
    EXPECT_TRUE(number("spacingX")->isHidden());
    EXPECT_TRUE(number("spacingY")->isHidden());
    EXPECT_TRUE(number("originX")->isHidden());
    auto enabled = widget->findChild<QAbstractButton*>("enabledCheck");
    ASSERT_TRUE(enabled);
    enabled->setChecked(false);
    EXPECT_FALSE(grid->isEnabled());
    EXPECT_FALSE(mode()->button(1)->isEnabled());
    EXPECT_FALSE(number("vp3X")->isEnabled());
    enabled->setChecked(true);
    EXPECT_TRUE(number("vp3X")->isEnabled());
    auto definition = grid->getPerspective();
    definition.points = 1;
    grid->setPerspective(definition);
    doc->ensureUpToDate();
    EXPECT_EQ(mode()->checkedId(), 1);
    EXPECT_TRUE(number("originX")->isHidden());
    EXPECT_FALSE(number("spacingX")->isHidden());
}

TEST_F(PerspectiveGridWidgetTest, ParametersUnitsAndUndo) {
    using Parameter = PerspectiveGridParameter;
    EXPECT_EQ(grid->getUnit()->abbr, "mm");
    const auto initial_divisions = grid->getPerspective().angular_divisions;
    const auto mm = Util::UnitTable::get().getUnit("mm");
    const auto scale = doc->getDocumentScale();
    const auto names = std::array{"vp1X", "vp1Y", "vp2X", "vp2Y", "vp3X", "vp3Y"};
    for (unsigned coordinate = 0; coordinate < names.size(); ++coordinate) {
        auto edit = number(names[coordinate]);
        ASSERT_TRUE(edit);
        const auto value = -20.5 + coordinate * 10;
        edit->setValue(value);
        const auto px = Util::Quantity::convert(value, mm, "px");
        const auto stored = grid->getPerspective().vanishing_points[coordinate / 2] * scale;
        EXPECT_NEAR(stored[coordinate % 2], px, 1e-5);
        EXPECT_NEAR(grid->getPerspectiveParameter(static_cast<Parameter>(coordinate)), px, 1e-5);
    }
    number("angularDivisions")->setValue(24);
    EXPECT_EQ(grid->getPerspective().angular_divisions, 24);
    EXPECT_DOUBLE_EQ(grid->getPerspective().radius, 12);
    EXPECT_TRUE(DocumentUndo::undo(doc.get()));
    doc->ensureUpToDate();
    EXPECT_DOUBLE_EQ(number("angularDivisions")->value(), initial_divisions);
    EXPECT_TRUE(DocumentUndo::redo(doc.get()));
    doc->ensureUpToDate();
    EXPECT_DOUBLE_EQ(number("angularDivisions")->value(), 24);
    mode()->button(1)->click();
    number("horizonAngle")->setValue(22.5);
    EXPECT_NEAR(grid->getPerspective().angle, M_PI / 8, 1e-12);
    auto tracker = widget->findChild<Linea::UI::UnitTracker*>();
    ASSERT_TRUE(tracker);
    const auto definition = grid->getPerspective();
    tracker->setActiveUnitByAbbr("px");
    EXPECT_EQ(grid->getPerspective(), definition);
    EXPECT_NEAR(number("vp1X")->value(), grid->getPerspectiveParameter(Parameter::VP1_X), 1e-5);
    EXPECT_EQ(number("vp1X")->suffix(), " px");
    change_perspective_grid_parameter(grid, Parameter::ANGULAR_DIVISIONS, Geom::infinity());
    EXPECT_EQ(grid->getPerspective().angular_divisions, 24);
}

TEST_F(PerspectiveGridWidgetTest, DimensionsUseDocumentScale) {
    doc->getReprRoot()->setAttribute("viewBox", "0 0 400 200");
    doc->getReprRoot()->setAttribute("preserveAspectRatio", "none");
    doc->ensureUpToDate();
    EXPECT_NE(doc->getDocumentScale()[Geom::X], doc->getDocumentScale()[Geom::Y]);
    for (auto type : {GridType::RECTANGULAR, GridType::AXONOMETRIC, GridType::MODULAR,
                      GridType::PERSPECTIVE}) {
        change_grid_type(grid, type);
        grid->setSpacing(Geom::Point(30, 40));
        grid->setOrigin(Geom::Point(10, 20));
        grid->getRepr()->setAttribute("gapx", "12");
        grid->getRepr()->setAttribute("gapy", "16");
        grid->getRepr()->setAttribute("marginx", "4");
        grid->getRepr()->setAttribute("marginy", "6");
        doc->ensureUpToDate();
        const auto scale = doc->getDocumentScale();
        for (auto unit : {"mm", "px", "in", "mm"}) {
            auto tracker = widget->findChild<Linea::UI::UnitTracker*>();
            tracker->setActiveUnitByAbbr(unit);
            const auto factor = Util::Quantity::convert(1, "px", unit);
            EXPECT_NEAR(number("spacingX")->value(), 30 * scale[Geom::X] * factor, 1e-6);
            EXPECT_NEAR(number("spacingY")->value(), 40 * scale[Geom::Y] * factor, 1e-6);
            if (type != GridType::PERSPECTIVE) {
                EXPECT_NEAR(number("originX")->value(), 10 * scale[Geom::X] * factor, 1e-6);
                EXPECT_NEAR(number("originY")->value(), 20 * scale[Geom::Y] * factor, 1e-6);
            }
            if (type == GridType::MODULAR) {
                EXPECT_NEAR(number("gapX")->value(), 12 * scale[Geom::X] * factor, 1e-6);
                EXPECT_NEAR(number("gapY")->value(), 16 * scale[Geom::Y] * factor, 1e-6);
                EXPECT_NEAR(number("marginX")->value(), 4 * scale[Geom::X] * factor, 1e-6);
                EXPECT_NEAR(number("marginY")->value(), 6 * scale[Geom::Y] * factor, 1e-6);
                EXPECT_NEAR(number("gapX")->minimum(), -15 * scale[Geom::X] * factor, 1e-6);
            }
        }
        number("spacingX")->setValue(25.4);
        number("spacingY")->setValue(12.7);
        EXPECT_NEAR(grid->getSpacing().x() * scale[Geom::X], 96, 1e-5);
        EXPECT_NEAR(grid->getSpacing().y() * scale[Geom::Y], 48, 1e-5);
        if (type != GridType::PERSPECTIVE) {
            number("originX")->setValue(-25.4);
            number("originY")->setValue(12.7);
            EXPECT_NEAR(grid->getOrigin().x() * scale[Geom::X], -96, 1e-5);
            EXPECT_NEAR(grid->getOrigin().y() * scale[Geom::Y], 48, 1e-5);
        }
        if (type == GridType::MODULAR) {
            number("gapX")->setValue(25.4);
            number("gapY")->setValue(12.7);
            doc->ensureUpToDate();
            number("marginX")->setValue(-2.54);
            number("marginY")->setValue(1.27);
            EXPECT_NEAR(grid->get_gap().x() * scale[Geom::X], 96, 1e-5);
            EXPECT_NEAR(grid->get_gap().y() * scale[Geom::Y], 48, 1e-5);
            EXPECT_NEAR(grid->get_margin().x() * scale[Geom::X], -9.6, 1e-5);
            EXPECT_NEAR(grid->get_margin().y() * scale[Geom::Y], 4.8, 1e-5);
        }
    }
}

TEST_F(PerspectiveGridWidgetTest, UnitChangesAreUndoableWithoutChangingGeometry) {
    const auto spacing = grid->getSpacing();
    const auto definition = grid->getPerspective();
    auto tracker = widget->findChild<Linea::UI::UnitTracker*>();
    tracker->setActiveUnitByAbbr("in");
    EXPECT_EQ(grid->getUnit()->abbr, "in");
    EXPECT_EQ(grid->getSpacing(), spacing);
    EXPECT_EQ(grid->getPerspective(), definition);
    EXPECT_TRUE(DocumentUndo::undo(doc.get()));
    doc->ensureUpToDate();
    EXPECT_EQ(grid->getUnit()->abbr, "mm");
    EXPECT_EQ(tracker->getActiveUnit()->abbr, "mm");
    EXPECT_TRUE(DocumentUndo::redo(doc.get()));
    doc->ensureUpToDate();
    EXPECT_EQ(tracker->getActiveUnit()->abbr, "in");
}

TEST_F(PerspectiveGridWidgetTest, TypeSelectionAndUndo) {
    auto types = widget->findChild<QComboBox*>("gridTypeCombo");
    ASSERT_TRUE(types);
    const auto perspective = types->findData(static_cast<int>(GridType::PERSPECTIVE));
    ASSERT_GE(perspective, 0);
    EXPECT_EQ(types->currentIndex(), perspective);
    types->setCurrentIndex(types->findData(static_cast<int>(GridType::RECTANGULAR)));
    EXPECT_EQ(grid->getType(), GridType::RECTANGULAR);
    EXPECT_TRUE(widget->findChild<QWidget*>("perspectiveSettings")->isHidden());
    EXPECT_FALSE(number("spacingY")->isHidden());
    EXPECT_TRUE(DocumentUndo::undo(doc.get()));
    doc->ensureUpToDate();
    EXPECT_EQ(grid->getType(), GridType::PERSPECTIVE);
    EXPECT_EQ(types->currentIndex(), perspective);
    types->setCurrentIndex(types->findData(static_cast<int>(GridType::AXONOMETRIC)));
    EXPECT_FALSE(number("angleX")->isHidden());
    EXPECT_TRUE(number("spacingX")->isHidden());
    types->setCurrentIndex(types->findData(static_cast<int>(GridType::MODULAR)));
    EXPECT_FALSE(number("gapX")->isHidden());
    EXPECT_FALSE(number("marginY")->isHidden());
    types->setCurrentIndex(perspective);
    EXPECT_EQ(grid->getType(), GridType::PERSPECTIVE);
    EXPECT_FALSE(widget->findChild<QWidget*>("perspectiveSettings")->isHidden());
    EXPECT_TRUE(number("angleX")->isHidden());
    EXPECT_TRUE(number("gapX")->isHidden());
}

TEST_F(PerspectiveGridDocument, CreateAndSwitchTypes) {
    auto doc =
        SPDocument::createNewDocFromMem("<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"800\" height=\"600\"/>");
    ASSERT_TRUE(doc);
    auto namedview = doc->getNamedView();
    ASSERT_TRUE(namedview);
    SPGrid::create_new(doc.get(), namedview->getRepr(), GridType::PERSPECTIVE);
    ASSERT_EQ(namedview->grids.size(), 1);
    auto grid = namedview->grids.front();
    EXPECT_EQ(grid->getType(), GridType::PERSPECTIVE);
    EXPECT_STREQ(grid->getSVGType(), "perspective");
    grid->setType(GridType::RECTANGULAR);
    EXPECT_EQ(grid->getType(), GridType::RECTANGULAR);
    grid->setType(GridType::PERSPECTIVE);
    EXPECT_EQ(grid->getType(), GridType::PERSPECTIVE);
}
