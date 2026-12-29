cmake_minimum_required(VERSION 3.21)
project(combat-wraith LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

file(READ "${CMAKE_CURRENT_SOURCE_DIR}/.github/version" WRAITH_VERSION)
string(STRIP "${WRAITH_VERSION}" WRAITH_VERSION)

# ---------------------------------------------------------------------------
# Portable core: no Windows headers, no ImGui, no GPU. The replay builder,
# CLI, help and their tests build on Windows, Linux and macOS.
# ---------------------------------------------------------------------------

add_library(combat-wraith-core STATIC
    src/replay.cpp
    src/replay_page.cpp
    src/replay_css.cpp
    src/replay_script.cpp
    src/replay_util.cpp
)
target_include_directories(combat-wraith-core PUBLIC src third_party/json)
target_compile_definitions(combat-wraith-core PUBLIC WRAITH_VERSION="${WRAITH_VERSION}")

# Headless replay CLI: --replay, --replay-summary, --version and --help work on
# every platform. It never reads process memory or opens a window.
add_executable(combat-wraith-cli
    src/cli_main.cpp
    src/agent.cpp
    src/flags.cpp
)
target_include_directories(combat-wraith-cli PRIVATE src third_party/json)
target_compile_definitions(combat-wraith-cli PRIVATE WRAITH_VERSION="${WRAITH_VERSION}")
target_link_libraries(combat-wraith-cli PRIVATE combat-wraith-core)

add_executable(combat-wraith-flags-test src/flags_test.cpp src/flags.cpp)
target_include_directories(combat-wraith-flags-test PRIVATE src)

# The draw list is plain data: these tests need no Windows, no GPU and no game.
add_executable(combat-wraith-drawlist-test src/drawlist_test.cpp)
target_include_directories(combat-wraith-drawlist-test PRIVATE src)

# The byte-pattern parser is pure too. A malformed token must reject the whole
# pattern instead of applying its valid prefix.
add_executable(combat-wraith-pattern-test src/pattern_test.cpp)
target_include_directories(combat-wraith-pattern-test PRIVATE src)

# The replay builder is plain data: no game, GPU or Windows API.
add_executable(combat-wraith-replay-test src/replay_test.cpp)
target_link_libraries(combat-wraith-replay-test PRIVATE combat-wraith-core)

# 1.69.0: the repo agent loop, memory and real checks. Pure data: no game,
# GPU or Windows API, so it runs on every platform.
add_executable(combat-wraith-agent-test
    src/agent_test.cpp
    src/agent.cpp
    src/flags.cpp
)
target_include_directories(combat-wraith-agent-test PRIVATE src third_party/json)
target_compile_definitions(combat-wraith-agent-test PRIVATE WRAITH_VERSION="${WRAITH_VERSION}")

# Version comparison, release JSON, SHA256SUMS.txt, the six-hour cache, the
# zip checks and the install script. Pure on every platform; on Windows the
# test also links update.cpp and runs the real unpack, stage and apply steps
# against temp folders and a fake exe.
add_executable(combat-wraith-update-test src/update_test.cpp)
target_include_directories(combat-wraith-update-test PRIVATE src third_party/json)
if(WIN32)
    target_sources(combat-wraith-update-test PRIVATE src/update.cpp)
    target_link_libraries(combat-wraith-update-test PRIVATE winhttp bcrypt shell32)
endif()

# Same parser and help text as the overlay, with no game or Windows API. The
# README truth check runs this on Linux and the full exe on Windows.
add_executable(combat-wraith-help src/help_main.cpp src/flags.cpp src/usage.cpp)
target_include_directories(combat-wraith-help PRIVATE src)
target_compile_definitions(combat-wraith-help PRIVATE WRAITH_VERSION="${WRAITH_VERSION}")

# ---------------------------------------------------------------------------
# Windows overlay. ImGui, DirectX 11, Win32 memory access and the overlay
# window only exist here; the portable targets above are the same on all hosts.
# ---------------------------------------------------------------------------

# Dependencies are vendored under third_party/ so the build works offline.
# The header-only stb_truetype lives there too, so the software menu preview
# needs this include directory on Linux and macOS even without imgui_lib.
if (EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/imgui/imgui.cpp")
    set(IMGUI_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/imgui")
endif()

if(WIN32)
    if (NOT IMGUI_DIR)
        include(FetchContent)
        # Closest upstream release to the kit's 1.90 WIP tree, used only when the
        # vendored copy is missing.
        FetchContent_Declare(imgui
            GIT_REPOSITORY https://github.com/ocornut/imgui.git
            GIT_TAG        v1.90.9
            GIT_SHALLOW    TRUE)
        FetchContent_MakeAvailable(imgui)
        set(IMGUI_DIR "${imgui_SOURCE_DIR}")
    endif()

    add_library(imgui_lib STATIC
        ${IMGUI_DIR}/imgui.cpp
        ${IMGUI_DIR}/imgui_draw.cpp
        ${IMGUI_DIR}/imgui_tables.cpp
        ${IMGUI_DIR}/imgui_widgets.cpp
        ${IMGUI_DIR}/backends/imgui_impl_dx11.cpp
        ${IMGUI_DIR}/backends/imgui_impl_win32.cpp
    )
    target_include_directories(imgui_lib PUBLIC ${IMGUI_DIR} ${IMGUI_DIR}/backends)

    add_executable(combat-wraith
        src/main.cpp
        src/agent.cpp
        src/flags.cpp
        src/usage.cpp
        src/config.cpp
        src/gameplay.cpp
        src/render.cpp
        src/menu.cpp
        src/menu_imgui.cpp
        src/keys.cpp
        src/settings.cpp
        src/modes.cpp
        src/trace.cpp
        src/replay_page.cpp
        src/replay_css.cpp
        src/replay_script.cpp
        src/replay_util.cpp
        src/replay.cpp
        src/shot.cpp
        src/update.cpp
        src/fonts_poppins.cpp
    )
    target_include_directories(combat-wraith PRIVATE src third_party/json)
    target_link_libraries(combat-wraith PRIVATE imgui_lib d3d11 dxgi dwmapi user32 gdi32 shell32 windowscodecs ole32 winhttp bcrypt)
    target_compile_definitions(combat-wraith PRIVATE WRAITH_VERSION="${WRAITH_VERSION}")

    add_executable(combat-wraith-tests tests.cpp fixture.cpp src/config.cpp src/settings.cpp src/modes.cpp src/keys.cpp)
    target_include_directories(combat-wraith-tests PRIVATE src third_party/json)
    target_link_libraries(combat-wraith-tests PRIVATE user32)

    add_custom_command(TARGET combat-wraith POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${CMAKE_CURRENT_SOURCE_DIR}/offsets.json
            $<TARGET_FILE_DIR:combat-wraith>/offsets.json)
endif()

enable_testing()
add_test(NAME combat-wraith-flags-test COMMAND combat-wraith-flags-test)
add_test(NAME combat-wraith-drawlist-test COMMAND combat-wraith-drawlist-test)
add_test(NAME combat-wraith-pattern-test COMMAND combat-wraith-pattern-test)
add_test(NAME combat-wraith-replay-test COMMAND combat-wraith-replay-test)
add_test(NAME combat-wraith-agent-test COMMAND combat-wraith-agent-test)
add_test(NAME combat-wraith-update-test COMMAND combat-wraith-update-test)
if(WIN32)
    add_test(NAME combat-wraith-tests COMMAND combat-wraith-tests)
endif()

find_program(WRAITH_PYTHON3 NAMES python3 python)
if(WRAITH_PYTHON3 AND WIN32)
    # --settings-check reads a file and prints the keys, so a clean file must
    # exit 0 without opening the overlay, and the overlay toggle key must show
    # up in the key line and in the shared-key report.
    add_test(NAME settings-check
        COMMAND ${CMAKE_COMMAND} -E env PYTHONPATH=
            ${WRAITH_PYTHON3} ${CMAKE_CURRENT_SOURCE_DIR}/tools/check_settings_check.py
            --exe $<TARGET_FILE:combat-wraith>)
    # 1.69.0: the repo agent flags run headless on the built overlay exe.
    add_test(NAME agent-cli
        COMMAND ${CMAKE_COMMAND} -E env PYTHONPATH=
            ${WRAITH_PYTHON3} ${CMAKE_CURRENT_SOURCE_DIR}/tools/check_agent_cli.py
            --exe $<TARGET_FILE:combat-wraith>)
endif()

if(WRAITH_PYTHON3)
    add_test(NAME cli-replay
        COMMAND ${CMAKE_COMMAND} -E env PYTHONPATH=
            ${WRAITH_PYTHON3} ${CMAKE_CURRENT_SOURCE_DIR}/tools/check_cli.py
            --exe $<TARGET_FILE:combat-wraith-cli>
            --trace ${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/trace.json)
    add_test(NAME agent-cli-portable
        COMMAND ${CMAKE_COMMAND} -E env PYTHONPATH=
            ${WRAITH_PYTHON3} ${CMAKE_CURRENT_SOURCE_DIR}/tools/check_agent_cli.py
            --exe $<TARGET_FILE:combat-wraith-cli>)
endif()

# The menu preview needs no Windows, no GPU and no ImGui. It builds the same
# menu.cpp the overlay uses, then the software backend rasterizes the list.
if(NOT WIN32)
    find_package(ZLIB REQUIRED)
    add_executable(combat-wraith-menu
        src/menu.cpp
        src/menu_shot.cpp
        src/keys.cpp
        src/settings.cpp
        src/software.cpp
        src/fonts_poppins.cpp
    )
    target_include_directories(combat-wraith-menu PRIVATE src third_party/json ${IMGUI_DIR})
    target_link_libraries(combat-wraith-menu PRIVATE ZLIB::ZLIB)
    target_compile_definitions(combat-wraith-menu PRIVATE WRAITH_VERSION="${WRAITH_VERSION}")
    target_compile_options(combat-wraith-menu PRIVATE -Wall -Wextra)
    add_test(NAME menu-shot
        COMMAND ${CMAKE_COMMAND} -E env PYTHONPATH=
            python3 ${CMAKE_CURRENT_SOURCE_DIR}/tools/check_shot.py
            $<TARGET_FILE:combat-wraith-menu> ${CMAKE_CURRENT_BINARY_DIR}/menu-shot.png)
    # `--page abc` used to parse as page 0 and exit 0, so a typo produced a
    # valid-looking screenshot of the wrong page. It must fail instead.
    add_test(NAME menu-page-rejects-text
        COMMAND combat-wraith-menu
            --shot ${CMAKE_CURRENT_BINARY_DIR}/menu-page-text.png --page abc)
    set_tests_properties(menu-page-rejects-text PROPERTIES WILL_FAIL TRUE)

    # The click path needs no window and no ImGui.
    add_executable(combat-wraith-menu-test
        src/menu_test.cpp
        src/menu.cpp
        src/keys.cpp
        src/settings.cpp
    )
    target_include_directories(combat-wraith-menu-test PRIVATE src third_party/json)
    target_compile_options(combat-wraith-menu-test PRIVATE -Wall -Wextra)
    add_test(NAME menu-clicks COMMAND combat-wraith-menu-test)
endif()

# The flag check runs through cmake -P, so it needs no compiler and no Windows.
# It asks wraith_flags_for() for each compiler id, the same call the build makes.
add_test(NAME compiler-flags-script
    COMMAND ${CMAKE_COMMAND} -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/CheckCompilerFlags.cmake)
if (WRAITH_PYTHON3)
    add_test(NAME compiler-flags-impl
        COMMAND ${CMAKE_COMMAND} -E env CMAKE=${CMAKE_COMMAND}
            ${WRAITH_PYTHON3} ${CMAKE_CURRENT_SOURCE_DIR}/tools/test_compiler_flags.py)
    # The workflows are the other place a flag can appear. This test compares
    # every cmake step with the same lists, so a Windows job that passes a gcc
    # flag fails here on Linux.
    add_test(NAME compiler-flags-workflows
        COMMAND ${CMAKE_COMMAND} -E env CMAKE=${CMAKE_COMMAND}
            ${WRAITH_PYTHON3} ${CMAKE_CURRENT_SOURCE_DIR}/tools/check_workflow_flags.py)
endif()

# The lists live in cmake/CompilerFlags.cmake. The build and the ctest check
# select them through the same function, wraith_flags_for().
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/CompilerFlags.cmake)
wraith_apply_warnings(combat-wraith-core)
wraith_apply_warnings(combat-wraith-cli)
wraith_apply_warnings(combat-wraith-drawlist-test)
wraith_apply_warnings(combat-wraith-flags-test)
wraith_apply_warnings(combat-wraith-pattern-test)
wraith_apply_warnings(combat-wraith-replay-test)
wraith_apply_warnings(combat-wraith-agent-test)
wraith_apply_warnings(combat-wraith-update-test)
if(WIN32)
    wraith_apply_warnings(combat-wraith)
    wraith_apply_warnings(combat-wraith-tests)
endif()
if (MSVC)
    # The vendored kit tree is not /W4-clean; build.bat and the README already
    # document /W0 for it while src stays strict. Keep CMake on the same rule.
    target_compile_options(imgui_lib PRIVATE /W0)
    target_compile_definitions(combat-wraith PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX WIN32_LEAN_AND_MEAN)
    target_compile_definitions(combat-wraith-tests PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX WIN32_LEAN_AND_MEAN)
endif()
