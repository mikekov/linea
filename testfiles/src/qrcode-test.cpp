#include <array>
#include <utility>

#include <glibmm/fileutils.h>
#include <gtest/gtest.h>
#include <zlib.h>

#include "script/script-engine.h"

namespace {

using Linea::Script::Engine;

class QRCodeTest : public testing::Test {
protected:
    void checksum(const std::string& source, unsigned long expected, const Engine::Parameters& parameters = {}) {
        std::string output;
        const auto error = engine.evaluate({"qrcode-test", source}, [&](std::string_view text) { output += text; }, {}, parameters);
        ASSERT_TRUE(error.message.empty()) << error.message;
        ASSERT_FALSE(output.empty());
        ASSERT_EQ(output.back(), '\n');
        output.pop_back();
        EXPECT_EQ(adler32(1, reinterpret_cast<const Bytef*>(output.data()), output.size()), expected);
    }

    void matrix(const std::string& text, int mode, int version, int correction, int expected_version,
                unsigned long expected, const std::string& encoding = "") {
        SCOPED_TRACE("mode=" + std::to_string(mode) + " version=" + std::to_string(version) +
                     " correction=" + std::to_string(correction));
        checksum(R"lua(
            local p = linea.parameters
            local text = p.encoding~='' and linea.encode_text(p.text,p.encoding) or p.text
            local matrix = require('linea.barcode.qrcode').encode(text, {
                mode=p.mode, version=p.version, correction=p.correction,
            })
            assert(matrix.version==p.expected_version)
            assert(matrix.width==p.expected_version*4+17 and matrix.height==matrix.width)
            local cells = {}
            for _,row in ipairs(matrix.modules) do
                assert(#row==matrix.width)
                for _,value in ipairs(row) do
                    assert(value==0 or value==1)
                    cells[#cells+1]=string.char(value)
                end
            end
            print(table.concat(cells))
        )lua", expected, {{"text",text}, {"mode",mode}, {"version",version}, {"correction",correction},
                           {"expected_version",expected_version}, {"encoding",encoding}});
    }

    Engine engine;
};

TEST_F(QRCodeTest, MatchesAllPythonLookupTables) {
    for (const auto& [name, expected] : {std::pair{"blocks",2795606472ul}, {"positions",3972540369ul}}) {
        checksum(R"lua(
            local values = {}
            for _,row in ipairs(require('linea.barcode.qrcode_tables')[linea.parameters.name]) do
                for _,value in ipairs(row) do values[#values+1]=string.char(value) end
            end
            print(table.concat(values))
        )lua", expected, {{"name",std::string(name)}});
    }
}

TEST_F(QRCodeTest, MatchesPythonAcrossVersionsAndCorrectionLevels) {
    struct Case { int version; std::array<unsigned long,4> checksums; };
    const Case cases[] = {
        {1, {3405185255ul,3413508331ul,3285582047ul,3438215397ul}},
        {2, {2467627337ul,2437480767ul,2298282297ul,2337341763ul}},
        {7, {1902707675ul,4041016309ul,4200662025ul,874513377ul}},
        {10,{1953236563ul,1623852651ul,450823765ul,3114665575ul}},
        {27,{841948643ul,2604801577ul,518331935ul,3435142887ul}},
        {40,{2292923409ul,2149858345ul,2111061197ul,1923366363ul}},
    };
    constexpr int levels[] = {1,0,3,2};
    for (const auto& test : cases) {
        for (int i=0; i<4; ++i) {
            matrix("HELLO",0,test.version,levels[i],test.version,test.checksums[i]);
        }
    }
}

TEST_F(QRCodeTest, MatchesPythonAutomaticSizingAndAllDataModes) {
    struct Case { const char* text; std::array<int,4> versions; std::array<unsigned long,4> checksums; };
    const Case cases[] = {
        {"Hello\nQR", {1,1,1,2}, {3359834341ul,3236167899ul,3385589987ul,2207121723ul}},
        {"012345678901234567890123456789", {1,1,2,2}, {3423207657ul,3560964335ul,2531131711ul,2385969471ul}},
        {"HELLO WORLD $%*+-./:0123", {1,2,2,3}, {3450667241ul,2321875263ul,2407924033ul,2933129645ul}},
    };
    constexpr int levels[] = {1,0,3,2};
    for (int mode=0; mode<3; ++mode) {
        for (int i=0; i<4; ++i) {
            matrix(cases[mode].text,mode,0,levels[i],cases[mode].versions[i],cases[mode].checksums[i]);
        }
    }
    matrix(std::string(14,'A'),0,0,0,1,3151626459ul);
    matrix(std::string(15,'A'),0,0,0,2,2512912711ul);
    matrix(std::string(2000,'A'),0,0,1,33,759309989ul);
}

TEST_F(QRCodeTest, MatchesPythonCharacterEncodings) {
    matrix("Café",0,0,0,1,3516137711ul,"latin_1");
    matrix("Zażółć",0,0,0,1,3367174363ul,"cp1250");
    matrix("café €",0,0,0,1,3369795811ul,"cp1252");
    matrix("你好QR",0,0,0,1,3358851301ul,"utf_8");
}

TEST_F(QRCodeTest, EntryScriptRunsEveryDrawingOption) {
    const auto entry = Glib::file_get_contents(std::string(INKSCAPE_SHARE_DIR) + "/extensions/render_barcode_qrcode.lua");
    const std::pair<const char*,const char*> options[] = {
        {"smooth","neutral"}, {"smooth","greedy"}, {"smooth","proud"},
        {"pathpreset","simple"}, {"pathpreset","circle"}, {"selection",""}, {"symbol",""},
    };
    for (const auto& [drawtype,value] : options) {
        for (bool invert : {false,true}) {
            SCOPED_TRACE(std::string(drawtype) + ":" + value + (invert ? ":inverted" : ""));
            const auto error = engine.evaluate({"qrcode-entry", R"lua(
                local function element(tag,attributes)
                    local node = {tag=tag,attributes=attributes,children={}}
                    function node:create_local(tag,attributes)
                        local child = element(tag,attributes)
                        self.children[#self.children+1] = child
                        return child
                    end
                    return node
                end
                local reference = {id='motif'}
                function reference:bounding_box() return {width=2,height=4} end
                local document = {}
                local rendered
                function document:object(id) assert(id=='motif'); return reference end
                function document:viewport_center() return 20,30 end
                function document:unit_to_user(value,unit) assert(value==1 and unit=='px'); return 0.5 end
                function document:create_svg(tag,attributes)
                    rendered = element(tag,attributes)
                    return rendered
                end
                linea.document = function() return document end
                linea.selection = function() return {items=function() return {reference} end} end
            )lua" + entry + R"lua(
                assert(rendered.tag=='g' and rendered.attributes.id=='qr-test')
                assert(rendered.attributes.transform=='translate(20,30) scale(0.5)')
                assert(rendered.label=='QR Code: HELLO' and #rendered.children==2)
                local background,foreground = rendered.children[1],rendered.children[2]
                assert(background.tag=='rect' and background.attributes.width==116 and background.attributes.height==116)
                assert(background.attributes.style=='stroke:none;fill:'..(linea.parameters.invert and 'black' or 'white'))
                assert(foreground.attributes.style=='stroke:none;fill:'..(linea.parameters.invert and 'white' or 'black'))
                assert(#foreground.children==1)
                local drawing = foreground.children[1]
                if linea.parameters.drawtype=='symbol' or linea.parameters.drawtype=='selection' then
                    assert(drawing.tag=='g' and #drawing.children>0)
                    for _,clone in ipairs(drawing.children) do
                        assert(clone.tag=='use' and clone.attributes['xlink:href']=='#motif')
                        assert(clone.attributes.transform=='scale(2,1)')
                    end
                else
                    assert(drawing.tag=='path' and #drawing.attributes.d>0)
                    assert(not drawing.attributes.d:find('nan'))
                end
            )lua"}, {}, {}, {{"text",std::string("HELLO")}, {"drawtype",std::string(drawtype)},
                            {"smoothness",std::string(value)}, {"pathtype",std::string(value)}, {"invert",invert},
                            {"groupid",std::string("qr-test")}, {"symbolid",std::string("motif")}});
            EXPECT_TRUE(error.message.empty()) << error.message;
        }
    }
}

TEST_F(QRCodeTest, RejectsInvalidInputAndOverflow) {
    const auto error = engine.evaluate({"qrcode-errors", R"lua(
        local encode = require('linea.barcode.qrcode').encode
        assert(not pcall(encode,'',{}))
        assert(not pcall(encode,'12x',{mode=1}))
        assert(not pcall(encode,'lowercase',{mode=2}))
        assert(not pcall(encode,'ABC',{version=41}))
        assert(not pcall(encode,string.rep('A',15),{version=1,correction=0}))
        assert(not pcall(encode,string.rep('A',3000),{}))
        assert(not pcall(linea.encode_text,'你好','latin_1'))
    )lua"});
    EXPECT_TRUE(error.message.empty()) << error.message;
}

}
