#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>

#include <glib.h>
#include <gtest/gtest.h>

#include "script/script-engine.h"

namespace {

using Linea::Script::Engine;

class ScriptEngineTest : public testing::Test {
protected:
    void SetUp() override {
        if (auto value = g_getenv("INKSCAPE_EXTENSIONS_DIR")) {
            previous_extensions = value;
        }
        auto directory = g_dir_make_tmp("linea-lua-XXXXXX", nullptr);
        ASSERT_NE(directory, nullptr);
        root = directory;
        g_free(directory);
        g_setenv("INKSCAPE_EXTENSIONS_DIR", root.string().c_str(), true);
        engine = std::make_unique<Engine>();
    }

    void TearDown() override {
        engine.reset();
        if (previous_extensions) {
            g_setenv("INKSCAPE_EXTENSIONS_DIR", previous_extensions->c_str(), true);
        } else {
            g_unsetenv("INKSCAPE_EXTENSIONS_DIR");
        }
        std::filesystem::remove_all(root);
    }

    void module(const std::string& name, const std::string& text) {
        auto path = root / "lua" / name;
        std::filesystem::create_directories(path.parent_path());
        std::ofstream stream(path, std::ios::binary);
        stream << text;
        ASSERT_TRUE(stream.good());
    }

    void succeeds(const std::string& text) {
        auto error = engine->evaluate({"module-test", text});
        EXPECT_TRUE(error.message.empty()) << error.message;
    }

    std::optional<std::string> previous_extensions;
    std::filesystem::path root;
    std::unique_ptr<Engine> engine;
};

TEST_F(ScriptEngineTest, LoadsNestedModulesAndCachesAcrossInvocations) {
    module("example/value.lua", "return {value = 42}");
    module("example/init.lua", "return require('example.value')");
    succeeds("local a = require('example'); assert(a.value == 42); a.value = 43");
    succeeds("assert(require('example.value').value == 43)");
}

TEST_F(ScriptEngineTest, PreservesStandardRequireResults) {
    module("empty.lua", "");
    module("false_value.lua", "return false");
    module("arguments.lua", "local name, path = ...; return {name = name, path = path}");
    succeeds(R"lua(
        assert(require('empty') == true)
        assert(require('false_value') == false)
        local value, path = require('arguments')
        assert(value.name == 'arguments' and value.path == path)
        local cached, cached_path = require('arguments')
        assert(cached == value and cached_path == nil)
    )lua");
}

TEST_F(ScriptEngineTest, PrefersFileOverDirectoryModule) {
    module("example.lua", "return 42");
    module("example/init.lua", "return 99");
    succeeds("assert(require('example') == 42)");
}

TEST_F(ScriptEngineTest, KeepsModuleCachesSeparateBetweenEngines) {
    module("value.lua", "return {number = 42}");
    succeeds("require('value').number = 99");
    Engine other;
    auto error = other.evaluate({"module-test", "assert(require('value').number == 42)"});
    EXPECT_TRUE(error.message.empty()) << error.message;
}

TEST_F(ScriptEngineTest, IgnoresCurrentDirectory) {
    std::ofstream(root / "outside.lua") << "return 99";
    auto previous_directory = std::filesystem::current_path();
    std::filesystem::current_path(root);
    succeeds("assert(not pcall(require, 'outside'))");
    std::filesystem::current_path(previous_directory);
}

TEST_F(ScriptEngineTest, IgnoresAmbientLuaPath) {
    std::ofstream(root / "outside.lua") << "return 99";
    auto previous_path = g_strdup(g_getenv("LUA_PATH"));
    g_setenv("LUA_PATH", (root / "?.lua").string().c_str(), true);
    Engine other;
    if (previous_path) {
        g_setenv("LUA_PATH", previous_path, true);
    } else {
        g_unsetenv("LUA_PATH");
    }
    g_free(previous_path);
    auto error = other.evaluate({"module-test", "assert(not pcall(require, 'outside'))"});
    EXPECT_TRUE(error.message.empty()) << error.message;
}

TEST_F(ScriptEngineTest, RejectsInvalidNamesAndMissingModules) {
    succeeds(R"lua(
        for _, name in ipairs({'../escape', '/absolute', 'a/b', 'a\\b', '.a', 'a.',
                               'a..b', 'a-b', 'a\0b', ''}) do
            local ok, message = pcall(require, name)
            assert(not ok and message:find('invalid module name', 1, true))
        end
        local ok, message = pcall(require, 'linea_missing_module')
        assert(not ok and message:find('not found', 1, true))
    )lua");
}

TEST_F(ScriptEngineTest, DoesNotExposeNativeOrEnvironmentSearchers) {
    succeeds(R"lua(
        assert(package.loadlib == nil)
        assert(package.path == '' and package.cpath == '')
        assert(#package.searchers == 1)
        package.path = './?.lua'
        package.cpath = './?.so'
        assert(not pcall(require, 'socket'))
    )lua");
}

TEST_F(ScriptEngineTest, RejectsSymlinksOutsideRoot) {
    module("safe.lua", "return 42");
    auto outside = root / "outside.lua";
    std::ofstream(outside) << "return 99";
    std::filesystem::create_symlink(outside, root / "lua" / "escape.lua");
    succeeds("assert(require('safe') == 42); assert(not pcall(require, 'escape'))");
}

TEST_F(ScriptEngineTest, RejectsBytecodeAndReportsSyntaxErrors) {
    module("binary.lua", std::string("\x1bLua", 4));
    module("syntax.lua", "local = invalid");
    succeeds(R"lua(
        local ok, message = pcall(require, 'binary')
        assert(not ok and message:find('binary', 1, true))
        ok, message = pcall(require, 'syntax')
        assert(not ok and message:find('syntax.lua', 1, true))
    )lua");
}

TEST_F(ScriptEngineTest, RetriesFailedLoads) {
    module("retry.lua", "error('first load failed')");
    succeeds("assert(not pcall(require, 'retry'))");
    module("retry.lua", "return 42");
    succeeds("assert(require('retry') == 42)");
}

TEST_F(ScriptEngineTest, ReportsModuleLocationsAndBreakpoints) {
    module("location.lua", "local value = 42\nreturn value\n");
    auto path = std::filesystem::canonical(root / "lua" / "location.lua").string();
    engine->addBreakpoint(path, 2);
    bool module_line = false;
    bool module_pause = false;
    bool main_line = false;
    auto error = engine->evaluate({"module-test", "assert(require('location') == 42)"}, {},
        [&](const Engine::Event& event) {
            module_line |= event.kind == Engine::EventKind::Line && event.source == path && event.line == 2;
            module_pause |= event.kind == Engine::EventKind::Paused && event.source == path && event.line == 2;
            main_line |= event.kind == Engine::EventKind::Line && event.source == "module-test";
        });
    EXPECT_TRUE(error.message.empty()) << error.message;
    EXPECT_TRUE(module_line);
    EXPECT_TRUE(module_pause);
    EXPECT_TRUE(main_line);
}

TEST_F(ScriptEngineTest, CanAbortInsideModule) {
    module("loop.lua", "while true do end");
    auto error = engine->evaluate({"module-test", "require('loop')"}, {},
        [&](const Engine::Event& event) {
            if (event.kind == Engine::EventKind::Line && event.source.ends_with("/loop.lua")) {
                engine->abort();
            }
        });
    EXPECT_EQ(error.kind, Linea::Script::ErrorKind::Cancelled);
    EXPECT_FALSE(error.message.empty());
}

TEST_F(ScriptEngineTest, LoadsBundledExtensionModuleWithoutCachingContext) {
    succeeds(R"lua(
        local extension = require('linea.extension')
        local original_document = linea.document
        linea.document = function() return 'first document' end
        linea.parameters = {value = 1}
        local first = extension.context()
        linea.document = function() return 'second document' end
        linea.parameters = {value = 2}
        local second = extension.context()
        assert(first.document == 'first document' and first.parameters.value == 1)
        assert(second.document == 'second document' and second.parameters.value == 2)
        linea.document = original_document
    )lua");
}

}
