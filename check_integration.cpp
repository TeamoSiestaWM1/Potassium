// Owned integration TEST ONLY: upstream Luau ABI. Never cast native/client VM objects into this VM.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "compiler/compiler.h"
#include "core/encoder.h"
#include "files/workspace.h"
#include "Luau/BytecodeBuilder.h"
#include "lua.h"
#include "lualib.h"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <filesystem>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
enum operation { read_file, write_file, append_file, list_files, is_file, is_folder, make_folder, delete_file, delete_folder };
struct context {
    potassium::workspace files;
    // Result storage outlives every Lua callback, including Lua errors/longjmp during pushes.
    std::string bytes;
    std::vector<std::string> entries;
    explicit context(const std::filesystem::path& root) : files(root) {}
};
int filesystem_callback(lua_State* state) {
    auto* owner = static_cast<context*>(lua_touserdata(state, lua_upvalueindex(1)));
    const int method = lua_tointeger(state, lua_upvalueindex(2));
    if (!owner) luaL_error(state, "missing test workspace");
    if (lua_type(state, 1) != LUA_TSTRING) luaL_error(state, "path must be a string");
    const bool has_content = method == write_file || method == append_file;
    if (has_content && lua_type(state, 2) != LUA_TSTRING) luaL_error(state, "content must be a string");
    std::size_t path_length = 0, content_length = 0;
    const char* path = lua_tolstring(state, 1, &path_length);
    const char* content = has_content ? lua_tolstring(state, 2, &content_length) : "";
    char error[512]{};
    bool boolean_result = false;
    try {
        const std::string_view name(path, path_length), data(content, content_length);
        switch (method) {
        case read_file: owner->bytes = owner->files.readfile(name); break;
        case write_file: owner->files.writefile(name, data); break;
        case append_file: owner->files.appendfile(name, data); break;
        case list_files: owner->entries = owner->files.listfiles(name); break;
        case is_file: boolean_result = owner->files.isfile(name); break;
        case is_folder: boolean_result = owner->files.isfolder(name); break;
        case make_folder: owner->files.makefolder(name); break;
        case delete_file: owner->files.delfile(name); break;
        case delete_folder: owner->files.delfolder(name); break;
        default: throw std::logic_error("invalid test operation");
        }
    } catch (const std::exception& failure) {
        std::snprintf(error, sizeof(error), "%s", failure.what());
    } catch (...) {
        std::snprintf(error, sizeof(error), "%s", "unknown filesystem error");
    }
    // All C++ exception objects and operation temporaries are gone before raising a Lua error.
    if (error[0]) luaL_error(state, "%s", error);
    // No C++ RAII object lives in this frame while calling potentially failing Lua APIs.
    if (method == read_file) { lua_pushlstring(state, owner->bytes.data(), owner->bytes.size()); return 1; }
    if (method == is_file || method == is_folder) { lua_pushboolean(state, boolean_result); return 1; }
    if (method == list_files) {
        lua_newtable(state);
        for (std::size_t index = 0; index < owner->entries.size(); ++index) {
            lua_pushlstring(state, owner->entries[index].data(), owner->entries[index].size());
            lua_rawseti(state, -2, static_cast<int>(index + 1));
        }
        return 1;
    }
    return 0;
}
class test_encoder final : public Luau::BytecodeEncoder {
public:
    std::size_t functions = 0;
    void encode(std::uint32_t* words, std::size_t count) override {
        const std::vector<std::uint32_t> before(words, words + count);
        if (!potassium::encode({words, count})) throw std::runtime_error("truncated compiler instruction stream");
        for (std::size_t index = 0; index < count;) {
            const auto opcode = static_cast<std::uint8_t>((words[index] & 255U) * 203U);
            words[index] = (words[index] & 0xffffff00U) | opcode;
            index += potassium::instruction_words(opcode);
        }
        assert(std::equal(before.begin(), before.end(), words));
        ++functions;
    }
};
}
int main() {
    namespace fs = std::filesystem;
    const auto root = fs::temp_directory_path() / (L"potassium-owned-integration-" + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64()));
    assert(!fs::exists(root)); assert(fs::create_directory(root));
    struct cleanup { fs::path root; ~cleanup() { std::error_code error; fs::remove_all(root, error); } } cleanup_root{root};
    context owner(root); // Constructed before VM; outlives lua_close and its callback upvalues.
    std::unique_ptr<lua_State, decltype(&lua_close)> state(luaL_newstate(), lua_close);
    assert(state); luaL_openlibs(state.get());
    constexpr const char* names[] = {"readfile", "writefile", "appendfile", "listfiles", "isfile", "isfolder", "makefolder", "delfile", "delfolder"};
    for (int method = 0; method < 9; ++method) {
        lua_pushlightuserdata(state.get(), &owner); lua_pushinteger(state.get(), method);
        lua_pushcclosure(state.get(), filesystem_callback, names[method], 2);
        lua_setglobal(state.get(), names[method]);
    }
    const std::string source = R"lua(
local binary = string.char(65, 0, 255, 13, 10, 127)
makefolder("nested/deeper")
writefile("nested/data.bin", binary)
assert(readfile("nested/data.bin") == binary)
appendfile("nested/data.bin", binary)
assert(readfile("nested/data.bin") == binary .. binary)
assert(isfile("nested/data.bin") and not isfolder("nested/data.bin"))
assert(isfolder("nested/deeper") and not isfile("missing/parent/file"))
local found = false
for _, path in ipairs(listfiles("nested")) do if path == "nested/data.bin" then found = true end end
assert(found)
assert(not pcall(function() writefile("../escape", "bad") end))
assert(not pcall(function() writefile("bad" .. string.char(0) .. "path", "bad") end))
assert(not pcall(function() readfile(123) end))
assert(not pcall(function() writefile("wrong-type", 123) end))
assert(not pcall(function() readfile("absent") end))
appendfile("absent", "created")
assert(readfile("absent") == "created")
delfile("absent")
assert(not pcall(function() appendfile("blocked.exe", "bad") end))
writefile("empty", "")
assert(readfile("empty") == "")
delfile("empty")
delfolder("nested/deeper")
assert(not isfile("empty") and not isfolder("nested/deeper"))
return readfile("nested/data.bin")
)lua";
    const auto encoded = potassium::compile(source);
    assert(!encoded.empty() && encoded.front() != 0);
    test_encoder encoder;
    const auto ordinary = Luau::compile(source, {1, 2}, {}, &encoder);
    assert(encoder.functions > 0);
    assert(luau_load(state.get(), "=owned-integration", ordinary.data(), ordinary.size(), 0) == 0);
    const int status = lua_pcall(state.get(), 0, 1, 0);
    if (status) std::cerr << lua_tostring(state.get(), -1) << '\n';
    assert(status == 0);
    std::size_t size = 0; const char* bytes = lua_tolstring(state.get(), -1, &size);
    const std::string binary("A\0\xff\r\n\x7f", 6);
    assert(std::string_view(bytes, size) == binary + binary);
    assert(owner.files.readfile("nested/data.bin") == binary + binary);
    assert(!owner.files.isfile("wrong-type"));
    const auto invalid = potassium::compile("local =");
    assert(!invalid.empty() && invalid.front() == 0);
    lua_settop(state.get(), 0);
    assert(luau_load(state.get(), "=invalid-source", invalid.data(), invalid.size(), 0) != 0);
    assert(lua_type(state.get(), -1) == LUA_TSTRING);
    std::cout << "PASS: owned source compile, recovered encoder/inverse, upstream VM execution, nine real filesystem bindings, binary results, Lua errors, compile failure. TEST ABI only.\n";
}
