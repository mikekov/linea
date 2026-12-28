// SPDX-License-Identifier: GPL-2.0-or-later
#include "script-engine.h"

#include <algorithm>
#include <filesystem>
#include <regex>
#include <sstream>
#include <stdexcept>
#include <lua.hpp>

#include "script-bindings.h"
#include "io/resource.h"

namespace Linea::Script {
namespace {

Engine* engineFor(lua_State* state) {
    return *static_cast<Engine**>(lua_getextraspace(state));
}

std::pair<int, int> errorLocation(const std::string& message) {
    static const std::regex pattern(R"(:([0-9]+)(?::([0-9]+))?:)");
    std::smatch match;
    if (!std::regex_search(message, match, pattern)) {
        return {0, 0};
    }

    return {std::stoi(match[1].str()), match[2].matched ? std::stoi(match[2].str()) : 0};
}

bool validModuleName(std::string_view name) {
    bool start = true;
    for (char c : name) {
        const bool letter = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
        if (c == '.' && !start) {
            start = true;
        } else if (letter || (!start && c >= '0' && c <= '9')) {
            start = false;
        } else {
            return false;
        }
    }
    return !start;
}

int loadModule(lua_State* state, std::string_view name, const std::vector<std::string>& roots) {
    if (!validModuleName(name)) {
        lua_pushliteral(state, "invalid module name: expected dot-separated identifiers");
        return -1;
    }

    std::string relative(name);
    std::replace(relative.begin(), relative.end(), '.', '/');
    for (const auto& directory : roots) {
        std::error_code error;
        auto root = std::filesystem::canonical(directory, error);
        if (error) {
            continue;
        }
        for (const auto& suffix : {".lua", "/init.lua"}) {
            auto path = std::filesystem::canonical(root / (relative + suffix), error);
            if (error || !std::filesystem::is_regular_file(path, error)) {
                continue;
            }
            auto [root_end, path_end] = std::mismatch(root.begin(), root.end(), path.begin(), path.end());
            if (root_end != root.end() || path_end == path.end()) {
                continue;
            }
            auto filename = path.string();
            if (luaL_loadfilex(state, filename.c_str(), "t") != LUA_OK) {
                return -1;
            }
            lua_pushlstring(state, filename.data(), filename.size());
            return 2;
        }
    }

    lua_pushliteral(state, "no Lua source module in extension library roots");
    return 1;
}

} // namespace

Engine::Engine(LineaApplication* app)
    : _state(luaL_newstate())
    , _app(app) {
    if (!_state) {
        throw std::runtime_error("unable to create script state");
    }

    *static_cast<Engine**>(lua_getextraspace(_state)) = this;
    initialize();
}

Engine::~Engine() {
    if (_state) {
        lua_close(_state);
    }
}

void Engine::initialize() {
    luaL_requiref(_state, "_G", luaopen_base, 1);
    lua_pop(_state, 1);
    luaL_requiref(_state, LUA_TABLIBNAME, luaopen_table, 1);
    lua_pop(_state, 1);
    luaL_requiref(_state, LUA_STRLIBNAME, luaopen_string, 1);
    lua_pop(_state, 1);
    luaL_requiref(_state, LUA_MATHLIBNAME, luaopen_math, 1);
    lua_pop(_state, 1);
    luaL_requiref(_state, LUA_UTF8LIBNAME, luaopen_utf8, 1);
    lua_pop(_state, 1);

    initializeModules();

    lua_pushcfunction(_state, &Engine::print);
    lua_setglobal(_state, "print");
    lua_sethook(_state, &Engine::hook, LUA_MASKLINE | LUA_MASKCALL | LUA_MASKRET | LUA_MASKCOUNT, 1);
    registerBindings(_state, _app, this);
}

void Engine::initializeModules() {
    using namespace Linea::IO::Resource;
    for (auto domain : {USER, SHARED, SYSTEM}) {
        auto root = get_path_string(domain, EXTENSIONS, "lua");
        if (std::filesystem::path(root).is_absolute()) {
            _moduleRoots.push_back(std::move(root));
        }
    }

    lua_pushboolean(_state, true);
    lua_setfield(_state, LUA_REGISTRYINDEX, "LUA_NOENV");
    luaL_requiref(_state, LUA_LOADLIBNAME, luaopen_package, 1);
    for (const auto& field : {"loadlib", "searchpath"}) {
        lua_pushnil(_state);
        lua_setfield(_state, -2, field);
    }
    for (const auto& field : {"path", "cpath"}) {
        lua_pushliteral(_state, "");
        lua_setfield(_state, -2, field);
    }
    lua_newtable(_state);
    lua_pushcfunction(_state, &Engine::searchModule);
    lua_rawseti(_state, -2, 1);
    lua_setfield(_state, -2, "searchers");
    lua_pop(_state, 1);
    lua_getglobal(_state, "require");
    lua_pushcclosure(_state, &Engine::requireModule, 1);
    lua_setglobal(_state, "require");
}

int Engine::requireModule(lua_State* state) {
    size_t length = 0;
    const char* name = luaL_checklstring(state, 1, &length);
    if (!validModuleName(std::string_view(name, length))) {
        return luaL_error(state, "invalid module name: expected dot-separated identifiers");
    }
    lua_settop(state, 1);
    lua_pushvalue(state, lua_upvalueindex(1));
    lua_insert(state, 1);
    lua_call(state, 1, LUA_MULTRET);
    return lua_gettop(state);
}

int Engine::searchModule(lua_State* state) {
    size_t length = 0;
    const char* name = luaL_checklstring(state, 1, &length);
    const int result = loadModule(state, std::string_view(name, length), engineFor(state)->_moduleRoots);
    return result < 0 ? lua_error(state) : result;
}

void Engine::setApplication(LineaApplication* app) {
    _app = app;
    registerBindings(_state, _app, this);
}

void Engine::hook(lua_State* state, lua_Debug* debug) {
    if (auto engine = engineFor(state)) {
        engine->handleHook(debug);
    }
}

int Engine::print(lua_State* state) {
    auto engine = engineFor(state);
    if (!engine || !engine->_output) {
        return 0;
    }

    std::ostringstream output;
    const int count = lua_gettop(state);
    for (int i = 1; i <= count; ++i) {
        if (i > 1) {
            output << '\t';
        }
        size_t length = 0;
        const char* text = luaL_tolstring(state, i, &length);
        output.write(text, static_cast<std::streamsize>(length));
        lua_pop(state, 1);
    }
    output << '\n';
    engine->_output(output.str());
    return 0;
}

void Engine::handleHook(lua_Debug* debug) {
    if (_abortRequested) {
        luaL_error(_state, "script aborted");
        return;
    }

    if (debug->event == LUA_HOOKCOUNT) {
        return;
    }
    lua_getinfo(_state, "Sl", debug);
    std::string source = debug->source ? debug->source : _source;
    if (!source.empty() && (source.front() == '@' || source.front() == '=')) {
        source.erase(0, 1);
    }

    switch (debug->event) {
        case LUA_HOOKCALL:
            ++_callDepth;
            emit(EventKind::Call, source, debug->currentline);
            return;
        case LUA_HOOKRET:
        case LUA_HOOKTAILCALL:
            emit(EventKind::Return, source, debug->currentline);
            _callDepth = std::max(0, _callDepth - 1);
            return;
        case LUA_HOOKLINE:
            emit(EventKind::Line, source, debug->currentline);
            if (_breakpoints.contains({source, debug->currentline})) {
                emit(EventKind::Paused, source, debug->currentline);
            }
            if (_mode == RunMode::Steps && --_steps <= 0) {
                emit(EventKind::Paused, source, debug->currentline);
            }
            return;
        default:
            return;
    }
}

void Engine::emit(EventKind kind, std::string_view source, int line) {
    if (_events) {
        _events(Event{kind, std::string(source), line, _callDepth});
    }
}

Error Engine::makeError(ErrorKind kind, std::string message, std::string_view source) const {
    auto [line, column] = errorLocation(message);
    return Error{kind, std::move(message), line, column};
}

void Engine::setParameters(const Parameters& parameters) {
    lua_getglobal(_state, "linea");
    if (!lua_istable(_state, -1)) {
        lua_pop(_state, 1);
        return;
    }

    lua_newtable(_state);
    for (const auto& [name, value] : parameters) {
        std::visit(
            [this](const auto& primitive) {
                using T = std::decay_t<decltype(primitive)>;
                if constexpr (std::is_same_v<T, bool>) {
                    lua_pushboolean(_state, primitive);
                } else if constexpr (std::is_same_v<T, int>) {
                    lua_pushinteger(_state, primitive);
                } else if constexpr (std::is_same_v<T, double>) {
                    lua_pushnumber(_state, primitive);
                } else if constexpr (std::is_same_v<T, std::string>) {
                    lua_pushstring(_state, primitive.c_str());
                } else {
                    lua_pushnil(_state);
                }
            },
            value);
        lua_setfield(_state, -2, name.c_str());
    }
    lua_setfield(_state, -2, "parameters");
    lua_pop(_state, 1);
}

Error Engine::evaluate(const Source& source, Output output, EventCallback events, const Parameters& parameters) {
    _abortRequested = false;
    _modified = false;
    _callDepth = 0;
    _source = source.name;
    _output = std::move(output);
    _events = std::move(events);
    emit(EventKind::Started, _source);

    if (luaL_loadbufferx(_state, source.text.data(), source.text.size(), source.name.c_str(), nullptr) != LUA_OK) {
        std::string message = lua_tostring(_state, -1) ? lua_tostring(_state, -1) : "script parse failed";
        lua_pop(_state, 1);
        emit(EventKind::Failed, _source);
        return makeError(ErrorKind::Parse, std::move(message), _source);
    }

    setParameters(parameters);

    if (lua_pcall(_state, 0, LUA_MULTRET, 0) != LUA_OK) {
        std::string message = lua_tostring(_state, -1) ? lua_tostring(_state, -1) : "script failed";
        lua_pop(_state, 1);
        if (_abortRequested) {
            emit(EventKind::Aborted, _source);
            return makeError(ErrorKind::Cancelled, std::move(message), _source);
        }
        emit(EventKind::Failed, _source);
        return makeError(ErrorKind::Runtime, std::move(message), _source);
    }

    emit(EventKind::Finished, _source);
    return {};
}

void Engine::abort() {
    _abortRequested = true;
}

void Engine::setMode(RunMode mode, int steps) {
    _mode = mode;
    _steps = steps;
}

void Engine::addBreakpoint(std::string source, int line) {
    if (line > 0) {
        _breakpoints.emplace(std::move(source), line);
    }
}

void Engine::removeBreakpoint(std::string_view source, int line) {
    _breakpoints.erase({std::string(source), line});
}

void Engine::clearBreakpoints() {
    _breakpoints.clear();
}

} // namespace Linea::Script
