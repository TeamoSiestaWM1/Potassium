cmake_minimum_required(VERSION 3.20)
project(PotassiumRecoveredComponents LANGUAGES CXX C)
if(NOT WIN32)
    message(FATAL_ERROR "Recovered filesystem semantics currently require Windows")
endif()

# Manual-mapper invariant: zero static TLS (_tls_index / _Init_thread_header) across ALL C/C++ targets!
if(MSVC)
    add_compile_options($<$<COMPILE_LANGUAGE:CXX,C>:/Zc:threadSafeInit->)
endif()

enable_testing()
find_package(Python3 COMPONENTS Interpreter REQUIRED)

# Force native Roblox VM ABI across all unified DLL subsystems
set(DRAWING_USE_ROBLOX_VM ON CACHE BOOL "Link potassium_drawing against roblox_vm" FORCE)
set(SUNC_CLOSURES_USE_ROBLOX_VM ON CACHE BOOL "Link potassium_sunc_closures against roblox_vm" FORCE)
set(SUNC_ENGINE_USE_ROBLOX_VM ON CACHE BOOL "Link potassium_sunc_engine against roblox_vm" FORCE)

# Single shared encoder target to avoid LNK2005 duplicate symbols across compiler/decompiler/vm
add_library(potassium_encoder STATIC core/encoder.cpp)
target_compile_features(potassium_encoder PUBLIC cxx_std_20)
target_include_directories(potassium_encoder PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/core)

add_subdirectory(compiler)
add_subdirectory(crypto)
add_subdirectory(roblox_vm)
add_subdirectory(decompiler)
add_subdirectory(drawing)
add_subdirectory(sunc_closures)
add_subdirectory(sunc_engine)

add_library(potassium_files STATIC files/workspace.cpp)
target_compile_features(potassium_files PUBLIC cxx_std_20)
target_include_directories(potassium_files PUBLIC files)
add_executable(files-check files/check.cpp)
target_link_libraries(files-check PRIVATE potassium_files)

add_executable(encoder-check core/check_encoder.cpp)
target_compile_features(encoder-check PRIVATE cxx_std_20)
target_link_libraries(encoder-check PRIVATE potassium_encoder)

add_executable(vm-layout-check vm/check_layout.cpp)
target_compile_features(vm-layout-check PRIVATE cxx_std_20)

add_library(potassium_native_stack STATIC vm/reserved_stack.cpp vm/vm_runtime.cpp)
target_compile_features(potassium_native_stack PUBLIC cxx_std_20)
target_include_directories(potassium_native_stack PUBLIC vm)
target_link_libraries(potassium_native_stack PUBLIC Luau.Common potassium_encoder)

add_executable(native-stack-check vm/check_reserved_stack.cpp)
target_link_libraries(native-stack-check PRIVATE potassium_native_stack Luau.VM)
target_include_directories(native-stack-check PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/luau/VM/include
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/luau/Common/include
)

add_executable(vm-runtime-check vm/check_vm_runtime.cpp)
target_link_libraries(vm-runtime-check PRIVATE potassium_native_stack potassium_compiler Luau.VM)
target_include_directories(vm-runtime-check PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/luau/VM/include
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/luau/Common/include
)

add_library(potassium_http STATIC http/http.cpp)
target_compile_features(potassium_http PUBLIC cxx_std_20)
target_include_directories(potassium_http PUBLIC http)
target_link_libraries(potassium_http PUBLIC winhttp)
add_executable(http-check http/check.cpp)
target_link_libraries(http-check PRIVATE potassium_http)

add_executable(integration-check check_integration.cpp)
target_link_libraries(integration-check PRIVATE potassium_compiler potassium_files Luau.VM)
target_include_directories(integration-check PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/luau/VM/include
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/luau/Common/include
)

add_library(potassium_console STATIC console/console.cpp)
target_compile_features(potassium_console PUBLIC cxx_std_20)
target_include_directories(potassium_console PUBLIC console)
target_link_libraries(potassium_console PUBLIC user32)
add_executable(console-check console/check.cpp)
target_link_libraries(console-check PRIVATE potassium_console)

# Core Executor & Potassium.dll / module.dll (100% Native Roblox VM — ZERO Luau.VM!)
add_library(potassium_executor STATIC
    executor/scheduler.cpp
    executor/executor.cpp
    executor/client_peer.cpp
    executor/roblox_bridge.cpp
)
target_compile_features(potassium_executor PUBLIC cxx_std_20)
target_include_directories(potassium_executor PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/executor
    ${CMAKE_CURRENT_SOURCE_DIR}/roblox_vm/include
    ${CMAKE_CURRENT_SOURCE_DIR}/roblox_vm/src
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/luau/Common/include
)
target_link_libraries(potassium_executor PUBLIC
    roblox_vm
    potassium_sunc_closures
    potassium_sunc_engine
    potassium_drawing
    potassium_crypto
    potassium_http
    potassium_files
    potassium_console
    potassium_compiler
    potassium_decompiler
    potassium_native_stack
    Luau.Common
    ws2_32
    bcrypt
)

add_library(Potassium SHARED dll/dllmain.cpp)
set_target_properties(Potassium PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib"
    PDB_NAME "PotassiumDll"
)
target_link_libraries(Potassium PRIVATE potassium_executor)

# Post-build dual packaging:
# - `${CMAKE_BINARY_DIR}/bin/module.dll`   -> plaintext `.rdata` (LoadLibraryW / Hyperion Emulator / REA)
# - `${CMAKE_BINARY_DIR}/bin/Potassium.dll` -> `.rdata` XOR `0xC4` (shipped Stage 5/6 manual-mapper)
add_custom_command(TARGET Potassium POST_BUILD
    COMMAND ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/scripts/postbuild_potassium_dll.py"
        "$<TARGET_FILE:Potassium>"
        "${CMAKE_BINARY_DIR}/bin/module.dll"
    COMMENT "Verifying zero-TLS/OFT PE invariants, emitting module.dll (plaintext) and encoding Potassium.dll (.rdata ^= 0xC4)"
)

add_executable(executor-check executor/check_executor.cpp)
target_link_libraries(executor-check PRIVATE potassium_executor)

# Comprehensive 92 sUNC/UNC + 279-API + PE/Manual-Map verification suite
add_executable(sunc-84-check tests/check_sunc_84.cpp)
target_link_libraries(sunc-84-check PRIVATE potassium_executor potassium_decompiler)
add_dependencies(sunc-84-check Potassium)

# Attachment helper (bin/Potassium.exe)
add_library(potassium_injector STATIC
    injector/injector.cpp
    injector/nal_mapper.cpp
    injector/rdp_driver.cpp
)
target_compile_features(potassium_injector PUBLIC cxx_std_20)
target_include_directories(potassium_injector PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/injector)
target_link_libraries(potassium_injector PUBLIC bcrypt advapi32 user32 shell32)

add_executable(PotassiumInjector injector/main.cpp)
set_target_properties(PotassiumInjector PROPERTIES
    OUTPUT_NAME "Potassium"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    PDB_NAME "PotassiumInjector"
)
if(MSVC)
    target_link_options(PotassiumInjector PRIVATE "/MANIFESTUAC:level='requireAdministrator' uiAccess='false'")
endif()
target_link_libraries(PotassiumInjector PRIVATE potassium_injector)

# Non-elevated test helper (`PotassiumInjector.exe` in build root) picked up by `launcher-check` during CTest
add_executable(PotassiumInjectorCheckHelper injector/main.cpp)
set_target_properties(PotassiumInjectorCheckHelper PROPERTIES
    OUTPUT_NAME "PotassiumInjector"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
    PDB_NAME "PotassiumInjectorCheckHelper"
)
target_link_libraries(PotassiumInjectorCheckHelper PRIVATE potassium_injector)

add_executable(injector-check injector/check.cpp)
target_link_libraries(injector-check PRIVATE potassium_injector)

# Desktop Launcher backend (root Potassium.exe)
add_library(potassium_launcher STATIC
    launcher/ws_server.cpp
    launcher/mcp_server.cpp
    launcher/launcher.cpp
)
target_compile_features(potassium_launcher PUBLIC cxx_std_20)
target_include_directories(potassium_launcher PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/launcher)
target_link_libraries(potassium_launcher PUBLIC Luau.Ast Luau.Common ws2_32)

add_executable(PotassiumLauncher WIN32 launcher/main.cpp launcher/potassium.rc)
set_target_properties(PotassiumLauncher PROPERTIES
    OUTPUT_NAME "Potassium"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
    PDB_NAME "PotassiumLauncher"
)
if(MSVC)
    target_link_options(PotassiumLauncher PRIVATE
        "/ENTRY:mainCRTStartup"
        "/MANIFESTUAC:level='requireAdministrator' uiAccess='false'"
    )
endif()
target_link_libraries(PotassiumLauncher PRIVATE potassium_launcher dwmapi ole32 user32 gdi32 shell32)

add_executable(launcher-check launcher/check.cpp)
target_link_libraries(launcher-check PRIVATE potassium_launcher potassium_injector)
add_dependencies(launcher-check PotassiumInjectorCheckHelper)

# Full-system end-to-end check
add_executable(full-system-check check_full_system.cpp)
target_link_libraries(full-system-check PRIVATE
    potassium_decompiler
    potassium_executor
    potassium_injector
    potassium_launcher
    potassium_native_stack
)

if(MSVC)
    foreach(_chk
        encoder-check
        files-check
        vm-layout-check
        native-stack-check
        vm-runtime-check
        http-check
        integration-check
        console-check
        executor-check
        sunc-84-check
        injector-check
        launcher-check
        full-system-check
    )
        target_compile_options(${_chk} PRIVATE /UNDEBUG)
    endforeach()
    target_link_options(executor-check PRIVATE /STACK:4194304)
    target_link_options(sunc-84-check PRIVATE /STACK:4194304)
    target_link_options(full-system-check PRIVATE /STACK:4194304)
endif()

add_test(NAME encoder COMMAND encoder-check)
add_test(NAME compiler COMMAND compiler-check)
add_test(NAME filesystem COMMAND files-check)
add_test(NAME vm-storage COMMAND vm-layout-check)
add_test(NAME native-reserved-stack COMMAND native-stack-check)
add_test(NAME vm-runtime COMMAND vm-runtime-check)
add_test(NAME owned-vm-integration COMMAND integration-check)
add_test(NAME console-headless COMMAND console-check)
add_test(NAME crypto COMMAND crypto-check)
add_test(NAME decompiler COMMAND decompiler-check)
add_test(NAME executor COMMAND executor-check)
add_test(NAME sunc-84 COMMAND sunc-84-check "$<TARGET_FILE:Potassium>" "${CMAKE_BINARY_DIR}/bin/module.dll")
add_test(NAME injector COMMAND injector-check)
add_test(NAME launcher COMMAND launcher-check)
add_test(NAME full-system COMMAND full-system-check)
add_test(NAME http-loopback COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/http/check.py $<TARGET_FILE:http-check>)
