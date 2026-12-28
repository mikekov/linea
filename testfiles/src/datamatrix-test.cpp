#include <memory>

#include <glibmm/fileutils.h>
#include <gtest/gtest.h>

#include "desktop.h"
#include "document.h"
#include "document-undo.h"
#include "inkscape.h"
#include "layer-manager.h"
#include "linea-application.h"
#include "object/sp-item.h"
#include "object/sp-root.h"
#include "script/script-engine.h"
#include "selection.h"
#include "util/cast.h"

namespace {

using Linea::Script::Engine;

class DataMatrixTest : public testing::Test {
protected:
    void succeeds(const std::string& source, const Engine::Parameters& parameters = {}) {
        const std::string helpers = R"lua(
            local function check_matrix(matrix, checksum)
                assert(#matrix.modules == matrix.height)
                local a,b = 1,0
                for _, row in ipairs(matrix.modules) do
                    assert(#row == matrix.width)
                    for _, value in ipairs(row) do
                        assert(value == 0 or value == 1)
                        a = (a+value)%65521
                        b = (b+a)%65521
                    end
                end
                assert(b*65536+a == checksum, 'matrix differs from Python')
            end
        )lua";
        const auto error = engine.evaluate({"datamatrix-test", helpers + source}, {}, {}, parameters);
        EXPECT_TRUE(error.message.empty()) << error.message;
    }

    Engine engine;
};

class DataMatrixDocumentTest : public DataMatrixTest {
protected:
    void SetUp() override {
        Linea::Application::create(false);
        app = &LineaApplication::create();
        constexpr std::string_view svg = R"svg(
            <svg xmlns="http://www.w3.org/2000/svg" width="400" height="200" viewBox="0 0 200 100">
                <g id="layer" transform="translate(17,23) scale(3)">
                    <rect id="existing" x="0" y="0" width="1" height="1"/>
                </g>
            </svg>)svg";
        auto created = SPDocument::createNewDocFromMem(svg);
        ASSERT_NE(created, nullptr);
        doc = app->document_add(std::move(created));
        desktop = std::make_unique<SPDesktop>(doc->getNamedView());
        INKSCAPE.add_desktop(desktop.get());
        app->set_active_document(doc);
        app->set_active_desktop(desktop.get());
        desktop->layerManager().setCurrentLayer(doc->getObjectById("layer"));
        engine.setApplication(app);
    }

    void TearDown() override {
        if (desktop) {
            app->set_active_desktop(nullptr);
            INKSCAPE.remove_desktop(desktop.get());
            desktop.reset();
        }
        if (doc) {
            app->document_close(doc);
        }
    }

    LineaApplication* app = nullptr;
    SPDocument* doc = nullptr;
    std::unique_ptr<SPDesktop> desktop;
};

TEST_F(DataMatrixTest, MatchesPythonForEverySymbolSize) {
    succeeds(R"lua(
        local encoder = require('linea.barcode.datamatrix')
        local expected = {
          {'sq10',194248764,185532473}, {'sq12',354484301}, {'sq14',652148843},
          {'sq16',1136328843}, {'sq18',1816658097}, {'sq20',2672165076},
          {'sq22',3854958844}, {'sq24',1436811577}, {'sq26',3274375524},
          {'sq32',1301479993}, {'sq36',3610378952}, {'sq40',2497053574},
          {'sq44',4153476103}, {'sq48',831718608}, {'sq52',2768766400},
          {'sq64',3337947350}, {'sq72',676924204}, {'sq80',2796817864},
          {'sq88',460984425}, {'sq96',520033158}, {'sq104',874649290},
          {'sq120',1665539811}, {'sq132',3935708420}, {'sq144',2942512079},
          {'rect8x18',349175886}, {'rect8x32',1124860047}, {'rect12x26',1622016167},
          {'rect12x36',3119907053}, {'rect16x36',1373897017}, {'rect16x48',1536164266},
        }
        for _, case in ipairs(expected) do
            local matrices = encoder.encode('1234Foo',case[1])
            assert(#matrices == #case-1,case[1])
            local height,width = case[1]:match('^rect(%d+)x(%d+)$')
            local square = case[1]:match('^sq(%d+)$')
            for i, matrix in ipairs(matrices) do
                assert(matrix.width==tonumber(width or square) and matrix.height==tonumber(height or square))
                check_matrix(matrix,case[i+1])
            end
        end
    )lua");
}

TEST_F(DataMatrixTest, MatchesPythonAtCapacityAndAcrossMultipleSymbols) {
    succeeds(R"lua(
        local encoder = require('linea.barcode.datamatrix')
        local cases = {
          {'sq10',2,158138419}, {'sq10',3,164429877},
          {'sq10',4,164429877,170983481}, {'sq10',7,164429877,164429877,151388213},
          {'sq52',203,1447625728}, {'sq52',204,197657583},
          {'sq52',205,197657583,2760181177}, {'sq52',409,197657583,197657583,1939473829},
          {'sq144',1557,4177993569}, {'sq144',1558,2483101511},
          {'sq144',1559,2483101511,3477154757}, {'sq144',3117,2483101511,2483101511,2637114298},
        }
        for _, case in ipairs(cases) do
            local matrices = encoder.encode(string.rep('A',case[2]),case[1])
            assert(#matrices == #case-2)
            for i, matrix in ipairs(matrices) do check_matrix(matrix,case[i+2]) end
        end
    )lua");
}

TEST_F(DataMatrixTest, MatchesPythonCellForCellForSmallSymbol) {
    succeeds(R"lua(
        local matrix = require('linea.barcode.datamatrix').encode('ABC','sq10')[1]
        local rows = {
            '1010101010','1011001101','1000111100','1011001011','1010011000',
            '1011101011','1101011000','1110101101','1110001010','1111111111',
        }
        assert(matrix.width==10 and matrix.height==10)
        for y,row in ipairs(rows) do
            for x=1,#row do assert(matrix.modules[y][x]==tonumber(row:sub(x,x))) end
        end
    )lua");
}

TEST_F(DataMatrixTest, RejectsInvalidInput) {
    succeeds(R"lua(
        local encoder = require('linea.barcode.datamatrix')
        for _, case in ipairs({{'','sq10'},{'ABC','missing'},{utf8.char(0x1F600),'sq10'}}) do
            assert(not pcall(encoder.encode,case[1],case[2]))
        end
    )lua");
}

TEST_F(DataMatrixDocumentTest, RendersInScaledDocumentAndTransformedLayerAndSupportsUndo) {
    auto existing = doc->getObjectById("existing");
    desktop->getSelection()->set(existing);
    Linea::DocumentUndo::setUndoSensitive(doc, true);
    Linea::DocumentUndo::done(doc, RC_("Undo", "Initialize document"), "");
    Linea::DocumentUndo::clearUndo(doc);
    auto center = desktop->current_center() * desktop->dt2doc() * doc->getRoot()->c2p.inverse();
    const auto entry = Glib::file_get_contents(std::string(INKSCAPE_SHARE_DIR) + "/extensions/render_barcode_datamatrix.lua");
    succeeds(entry, {{"text", std::string("ABC")}, {"symbol", std::string("sq10")}, {"size", 3}});
    EXPECT_TRUE(engine.modified());
    doc->ensureUpToDate();
    auto layer = doc->getObjectById("layer");
    auto generated = cast<SPItem>(layer->lastChild());
    ASSERT_NE(generated, nullptr);
    EXPECT_STREQ(generated->getAttribute("inkscape:label").c_str(), "DataMatrix");
    const auto transform = generated->getRelativeTransform(doc->getRoot());
    const double expected[] = {1, 0, 0, 1, center.x(), center.y()};
    for (int i = 0; i < 6; ++i) {
        EXPECT_NEAR(transform[i], expected[i], 1e-6);
    }
    int count = 0;
    for (auto child : generated->childList(false)) {
        auto rectangle = cast<SPItem>(child);
        ASSERT_NE(rectangle, nullptr);
        const auto local = rectangle->getRelativeTransform(generated);
        for (int i = 0; i < 6; ++i) {
            EXPECT_NEAR(local[i], i == 0 || i == 3 ? 1 : 0, 1e-6);
        }
        EXPECT_STREQ(rectangle->getAttribute("width").c_str(), "3");
        EXPECT_STREQ(rectangle->getAttribute("height").c_str(), "3");
        ++count;
    }
    EXPECT_EQ(count, 60);
    EXPECT_EQ(desktop->getSelection()->single(), existing);
    Linea::DocumentUndo::done(doc, RC_("Undo", "DataMatrix"), "");
    EXPECT_TRUE(Linea::DocumentUndo::undo(doc));
    layer = doc->getObjectById("layer");
    EXPECT_EQ(layer->firstChild(), layer->lastChild());
    EXPECT_EQ(layer->firstChild(), doc->getObjectById("existing"));
}

TEST_F(DataMatrixTest, RendersRectanglesWithSpacingAndStyle) {
    const auto entry = Glib::file_get_contents(std::string(INKSCAPE_SHARE_DIR) + "/extensions/render_barcode_datamatrix.lua");
    succeeds(R"lua(
        local rectangles = {}
        local group = {}
        function group:create_local(tag, attributes)
            assert(tag=='rect')
            rectangles[#rectangles+1] = attributes
        end
        local document = {}
        function document:viewport_center() return 20,30 end
        function document:create_svg(tag, attributes)
            assert(tag=='g' and attributes.transform=='translate(20,30)')
            return group
        end
        linea.document = function() return document end
    )lua" + entry + R"lua(
        assert(group.label=='DataMatrix')
        local matrices = require('linea.barcode.datamatrix').encode('1234Foo','sq10')
        local index = 0
        for i,matrix in ipairs(matrices) do
            for y,row in ipairs(matrix.modules) do
                for x,value in ipairs(row) do
                    if value==1 then
                        index=index+1
                        local rectangle=rectangles[index]
                        assert(rectangle.x==(x-1)*3+(i-1)*45 and rectangle.y==(y-1)*3)
                        assert(rectangle.width==3 and rectangle.height==3)
                        assert(rectangle.style=='stroke:none;stroke-width:1;fill:#000000')
                    end
                end
            end
        end
        assert(#rectangles==index)
    )lua", {{"text", std::string("1234Foo")}, {"symbol", std::string("sq10")}, {"size", 3}});
}

}
