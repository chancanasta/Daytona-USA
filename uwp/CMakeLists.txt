cmake_minimum_required(VERSION 3.20)
project(daytona_uwp LANGUAGES C CXX)

# Our front end over the pinned upstream runtime (external/daytona-recomp).
# Built twice: desktop x64 (unit tests, headless smoke) and WindowsStore x64 (the app).
set(UP "${CMAKE_CURRENT_SOURCE_DIR}/../external/daytona-recomp" CACHE PATH "pinned upstream checkout")
set(M2_GEN_ROOT "${UP}/build-daytona/gen" CACHE PATH "generated game sources made by scripts/recompile.ps1")
option(DAYTONA_GEN_FAST_COMPILE "compile the generated game with /Od (desktop smoke/tests only: build is quick, speed numbers are meaningless)" OFF)
set(M2_ROMSET daytona)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# Exactness matters (upstream rules.md): /fp:strict, never fast-math. /bigobj: generated code has many labels per object.
add_compile_options(/W3 /fp:strict /bigobj /utf-8)
# The WindowsStore config turns on /sdl, which makes upstream's harmless warnings (C4146, C4996, C4703) errors.
if(CMAKE_SYSTEM_NAME STREQUAL "WindowsStore")
    add_compile_options(/sdl-)
endif()

# ---- Berkeley SoftFloat 3e (MSVC: upstream's portable platform header) ----
set(SOFTFLOAT_DIR ${UP}/extern/softfloat)
include(${UP}/cmake/softfloat_sources.cmake)
add_library(softfloat STATIC ${SOFTFLOAT_SOURCES})
target_include_directories(softfloat
    PUBLIC ${SOFTFLOAT_DIR}/source/include
    PRIVATE ${UP}/cmake/softfloat-portable ${SOFTFLOAT_DIR}/source/8086-SSE)
target_compile_definitions(softfloat PRIVATE
    SOFTFLOAT_ROUND_ODD SOFTFLOAT_FAST_DIV32TO16 SOFTFLOAT_FAST_DIV64TO32)
target_compile_definitions(softfloat PUBLIC SOFTFLOAT_FAST_INT64 LITTLEENDIAN=1
    $<$<COMPILE_LANGUAGE:C>:THREAD_LOCAL=__declspec\(thread\)>
    $<$<COMPILE_LANGUAGE:CXX>:THREAD_LOCAL=thread_local>)
set_target_properties(softfloat PROPERTIES C_STANDARD 11)

# ---- i960, trace, ymfm ----
add_library(i960 STATIC ${UP}/src/i960/isa.cpp ${UP}/src/i960/decode.cpp ${UP}/src/i960/reach.cpp ${UP}/src/i960/fp.cpp)
target_include_directories(i960 PUBLIC ${UP}/src)
target_link_libraries(i960 PUBLIC softfloat)

add_library(trace STATIC ${UP}/src/trace/trace.cpp)
target_include_directories(trace PUBLIC ${UP}/src)

set(YMFM_DIR ${UP}/extern/ymfm/src)
add_library(ymfm STATIC ${YMFM_DIR}/ymfm_opn.cpp ${YMFM_DIR}/ymfm_adpcm.cpp ${YMFM_DIR}/ymfm_ssg.cpp)
target_include_directories(ymfm SYSTEM PUBLIC ${YMFM_DIR})

# ---- the runtime the recompiled game runs on (upstream's own geo.cpp, not the Vita's) ----
# Mirrors upstream CMakeLists `runtime` minus the 7z reader (our ROM is a zip) and the link-play comm board's sockets.
set(RT ${UP}/src/runtime)
add_library(daytona_runtime STATIC
    ${RT}/cpu.cpp ${RT}/tgp.cpp ${RT}/m2_tgp_board.cpp ${RT}/geo.cpp ${RT}/raster.cpp ${RT}/video.cpp
    ${RT}/m2_board.cpp ${RT}/game_loop.cpp ${RT}/zip.cpp ${RT}/rom_import.cpp ${RT}/archive.cpp
    ${RT}/m2_replay_bus.cpp ${RT}/lockstep.cpp ${RT}/snd_cpu.cpp ${RT}/multipcm.cpp ${RT}/sound_board.cpp
    ${RT}/native_sample_mixer.cpp ${RT}/native_sound_sequencer.cpp ${RT}/native_sound_engine.cpp
    ${RT}/enhance.cpp ${RT}/comm_board.cpp)
target_include_directories(daytona_runtime PUBLIC ${UP}/src)
target_compile_definitions(daytona_runtime PUBLIC M2_ROMSET="${M2_ROMSET}")
target_link_libraries(daytona_runtime PUBLIC trace i960 ymfm)

# ---- the recompiled game (generated from the user's ROM; never committed) ----
foreach(f ${M2_GEN_ROOT}/${M2_ROMSET}/gen_table.cpp ${M2_GEN_ROOT}/${M2_ROMSET}_tgp/tgp_gen.cpp ${M2_GEN_ROOT}/${M2_ROMSET}_snd/snd_gen.cpp)
    if(NOT EXISTS ${f})
        message(FATAL_ERROR "Missing ${f}. Run scripts/recompile.ps1 first.")
    endif()
endforeach()
file(GLOB GEN_SOURCES CONFIGURE_DEPENDS ${M2_GEN_ROOT}/${M2_ROMSET}/*.cpp)
add_library(daytona_gen STATIC ${GEN_SOURCES}
    ${M2_GEN_ROOT}/${M2_ROMSET}_tgp/tgp_gen.cpp ${M2_GEN_ROOT}/${M2_ROMSET}_snd/snd_gen.cpp)
target_link_libraries(daytona_gen PUBLIC daytona_runtime)
if(DAYTONA_GEN_FAST_COMPILE)
    target_compile_options(daytona_gen PRIVATE /Od)
endif()

# ---- headless smoke (desktop only): proves the composed libraries boot the game ----
if(NOT CMAKE_SYSTEM_NAME STREQUAL "WindowsStore")
    add_executable(uwp_smoke tests/SmokeRun.cpp)
    target_link_libraries(uwp_smoke PRIVATE daytona_gen daytona_runtime)
endif()

# ---- platform-neutral core (unit-tested on the desktop) ----
add_library(uwpcore STATIC core/Settings.cpp core/InputMapper.cpp core/Pacing.cpp core/AudioQueue.cpp core/RomStore.cpp core/CabinetSetup.cpp core/PerfMeter.cpp core/Overlay.cpp core/RomMessages.cpp core/PadCapture.cpp core/SettingsMenu.cpp ${UP}/src/app/pacing.cpp)
target_include_directories(uwpcore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${UP}/platform/vita) # platform/vita/audio_rate.h only (SDL-free header)
target_link_libraries(uwpcore PUBLIC daytona_runtime)

if(NOT CMAKE_SYSTEM_NAME STREQUAL "WindowsStore")
    enable_testing()
    add_executable(uwp_tests tests/test_main.cpp tests/SettingsTests.cpp tests/InputMapperTests.cpp tests/PacingTests.cpp tests/AudioQueueTests.cpp tests/RomStoreTests.cpp tests/CabinetSetupTests.cpp tests/PerfTests.cpp tests/UiModelTests.cpp)
    target_include_directories(uwp_tests PRIVATE third_party)
    target_link_libraries(uwp_tests PRIVATE uwpcore daytona_gen)
    add_test(NAME uwp_tests COMMAND uwp_tests)
endif()

# ---- the UWP app (WindowsStore config only) ----
if(CMAKE_SYSTEM_NAME STREQUAL "WindowsStore")
    # Shaders are compiled at build time into headers: D3DCompile is not something to rely on at run time on the console.
    find_program(FXC fxc REQUIRED PATHS
        "$ENV{WindowsSdkDir}/bin/10.0.22621.0/x64"
        "C:/Program Files (x86)/Windows Kits/10/bin/10.0.22621.0/x64")
    set(SHADER_DIR ${CMAKE_CURRENT_BINARY_DIR}/shaders)
    file(MAKE_DIRECTORY ${SHADER_DIR})
    add_custom_command(OUTPUT ${SHADER_DIR}/Present_vs.h ${SHADER_DIR}/Present_ps.h
        COMMAND ${FXC} /nologo /T vs_4_0 /E VSMain /O3 /Fh ${SHADER_DIR}/Present_vs.h /Vn g_PresentVS ${CMAKE_CURRENT_SOURCE_DIR}/app/Present.hlsl
        COMMAND ${FXC} /nologo /T ps_4_0 /E PSMain /O3 /Fh ${SHADER_DIR}/Present_ps.h /Vn g_PresentPS ${CMAKE_CURRENT_SOURCE_DIR}/app/Present.hlsl
        DEPENDS app/Present.hlsl
        COMMENT "Compiling Present.hlsl")
    add_custom_command(OUTPUT ${SHADER_DIR}/ImGui_vs.h ${SHADER_DIR}/ImGui_ps.h
        COMMAND ${FXC} /nologo /T vs_4_0 /E VSMain /O3 /Fh ${SHADER_DIR}/ImGui_vs.h /Vn g_ImGuiVS ${CMAKE_CURRENT_SOURCE_DIR}/app/ImGui.hlsl
        COMMAND ${FXC} /nologo /T ps_4_0 /E PSMain /O3 /Fh ${SHADER_DIR}/ImGui_ps.h /Vn g_ImGuiPS ${CMAKE_CURRENT_SOURCE_DIR}/app/ImGui.hlsl
        DEPENDS app/ImGui.hlsl
        COMMENT "Compiling ImGui.hlsl")

    # Dear ImGui (pinned with the upstream checkout) with our DX11 backend (precompiled shaders; scripts/make-imgui-backend.py).
    set(IMGUI_DIR ${UP}/extern/imgui)
    add_library(imgui_uwp STATIC
        ${IMGUI_DIR}/imgui.cpp ${IMGUI_DIR}/imgui_draw.cpp ${IMGUI_DIR}/imgui_tables.cpp ${IMGUI_DIR}/imgui_widgets.cpp
        third_party/imgui_impl_dx11_uwp.cpp ${SHADER_DIR}/ImGui_vs.h ${SHADER_DIR}/ImGui_ps.h)
    target_include_directories(imgui_uwp PUBLIC ${IMGUI_DIR} ${IMGUI_DIR}/backends PRIVATE ${SHADER_DIR})
    target_compile_definitions(imgui_uwp PUBLIC IMGUI_DISABLE_DEFAULT_SHELL_FUNCTIONS IMGUI_DISABLE_WIN32_FUNCTIONS)
    target_link_libraries(imgui_uwp PUBLIC d3d11 dxgi)

    set(ASSETS
        app/Assets/StoreLogo.png app/Assets/Square44x44Logo.png app/Assets/Square150x150Logo.png
        app/Assets/Wide310x150Logo.png app/Assets/SplashScreen.png app/Assets/LICENSES.txt)
    set(FONT ${UP}/extern/imgui/misc/fonts/Roboto-Medium.ttf)
    add_executable(DaytonaUSA WIN32
        app/App.cpp app/Game.cpp app/Presenter.cpp app/AudioOut.cpp app/Gamepads.cpp app/Diag.cpp app/UsbImport.cpp app/Ui.cpp app/Screens.cpp
        ${SHADER_DIR}/Present_vs.h ${SHADER_DIR}/Present_ps.h
        app/Package.appxmanifest ${ASSETS})
    target_include_directories(DaytonaUSA PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SHADER_DIR} ${UP})
    target_link_libraries(DaytonaUSA PRIVATE uwpcore daytona_gen daytona_runtime imgui_uwp d3d11 dxgi xaudio2 WindowsApp)
    target_compile_definitions(DaytonaUSA PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
    set_target_properties(DaytonaUSA PROPERTIES VS_WINDOWS_TARGET_PLATFORM_MIN_VERSION 10.0.17763.0)
    set_source_files_properties(${ASSETS} PROPERTIES VS_DEPLOYMENT_CONTENT 1 VS_DEPLOYMENT_LOCATION "Assets")
    set_source_files_properties(app/Package.appxmanifest PROPERTIES VS_DEPLOYMENT_CONTENT 1)
    target_sources(DaytonaUSA PRIVATE ${FONT})
    set_source_files_properties(${FONT} PROPERTIES VS_DEPLOYMENT_CONTENT 1 VS_DEPLOYMENT_LOCATION "Assets")
endif()
