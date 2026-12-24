cmake_minimum_required(VERSION 3.22)
project(ClarityXL VERSION 1.2.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# Baseline build runs on every x64 CPU (SSE2). Faster code is selected at runtime (KFR and SimdMath.h).
if(MSVC)
    add_compile_options(/Oi /Ot)
endif()

# JUCE location: -DJUCE_DIR=... or ./JUCE next to this file
if(NOT DEFINED JUCE_DIR)
    set(JUCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/JUCE")
endif()
add_subdirectory(${JUCE_DIR} juce_build)

# KFR: FFT and vector types (GPL 2 or later). -DKFR_DIR=... uses a local checkout, else a pinned commit is fetched.
# Built from source, because its ready-made Windows files need the DLL runtime. KFR needs C++20: only clarity_math sees it.
include(FetchContent)
if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    message(WARNING "KFR's FFT is up to 20x slower when built with MSVC. Use Clang: cmake -T ClangCL ...")
endif()
set(KFR_ENABLE_DSP OFF CACHE BOOL "" FORCE)
set(KFR_ENABLE_IO OFF CACHE BOOL "" FORCE)
set(KFR_ENABLE_AUDIO OFF CACHE BOOL "" FORCE)
if(APPLE)   # universal binary: one KFR build for both CPUs, no runtime dispatch
    set(KFR_ENABLE_MULTIARCH OFF CACHE BOOL "" FORCE)
    set(KFR_ARCH sse41 CACHE STRING "" FORCE)
elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|amd64)$")
    set(KFR_ARCH sse2 CACHE STRING "" FORCE)   # baseline, never the CPU of the build machine
    set(KFR_ARCHS sse2 sse41 avx avx2)         # no AVX-512: GCC needs more than 8 GB of memory for it
endif()
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if(NOT DEFINED KFR_DIR)
    FetchContent_Declare(kfr GIT_REPOSITORY https://github.com/kfrlib/kfr.git
        GIT_TAG 0264374099c2dc01a21e9faa50c886cdee0ca823)   # 7.3.0
    FetchContent_GetProperties(kfr)
    if(NOT kfr_POPULATED)
        FetchContent_Populate(kfr)
    endif()
    set(KFR_DIR ${kfr_SOURCE_DIR})
endif()
set(CMAKE_CXX_STANDARD 20)
add_subdirectory(${KFR_DIR} kfr_build EXCLUDE_FROM_ALL)
set(CMAKE_CXX_STANDARD 17)
if(APPLE)   # KFR passes x86 flags to the arm64 half as well. SSE4.1 is the default for x86-64 on macOS anyway.
    get_target_property(kfr_flags kfr_dft COMPILE_OPTIONS)
    list(FILTER kfr_flags EXCLUDE REGEX "^-m")
    set_target_properties(kfr_dft PROPERTIES COMPILE_OPTIONS "${kfr_flags}")
endif()

add_library(clarity_math STATIC Source/RealFft.cpp Source/SimdMath.cpp)
target_include_directories(clarity_math PUBLIC Source)
target_link_libraries(clarity_math PRIVATE kfr kfr_dft)
# the vector kernels, once per instruction set
function(clarity_add_kernels name table)
    add_library(${name} OBJECT Source/SimdKernels.cpp)
    target_link_libraries(${name} PRIVATE kfr)
    target_compile_definitions(${name} PRIVATE CLARITY_KERNELS=${table})
    target_compile_options(${name} PRIVATE ${ARGN})
    if(MSVC AND NOT CMAKE_CXX_COMPILER_ID STREQUAL "Clang")   # without it every vector operation is a function call
        target_compile_definitions(${name} PRIVATE KFR_FORCE_INLINE_MSVC)
    endif()
    target_sources(clarity_math PRIVATE $<TARGET_OBJECTS:${name}>)
endfunction()
clarity_add_kernels(clarity_kernels_base baseKernels)
if(NOT APPLE AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|amd64)$")
    if(MSVC)
        clarity_add_kernels(clarity_kernels_avx2 avx2Kernels /arch:AVX2)
    else()
        clarity_add_kernels(clarity_kernels_avx2 avx2Kernels -mavx2 -mfma -mf16c)
    endif()
    target_compile_definitions(clarity_math PRIVATE CLARITY_HAS_AVX2_KERNELS=1)
endif()

juce_add_plugin(ClarityXL
    # EasyAudio Lite has its own IDs, so it can be installed next to EasyAudio
    COMPANY_NAME "EasyAudio"
    BUNDLE_ID "com.easyaudio.lite"
    PRODUCT_NAME "EasyAudio Lite"
    PLUGIN_MANUFACTURER_CODE Clrt
    PLUGIN_CODE EaLt
    FORMATS VST3 Standalone
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Restoration
)

# CLAP (1.5.4) via free-audio/clap-juce-extensions (MIT). -DCLARITY_CLAP=OFF to skip.
# -DCLAP_JUCE_EXTENSIONS_DIR=... uses a local checkout (with submodules), else a pinned commit is fetched.
option(CLARITY_CLAP "Build the CLAP plugin" ON)
if(CLARITY_CLAP)
    if(NOT DEFINED CLAP_JUCE_EXTENSIONS_DIR)
        include(FetchContent)
        FetchContent_Declare(clap_juce_extensions
            GIT_REPOSITORY https://github.com/free-audio/clap-juce-extensions.git
            GIT_TAG 6da5b6dc5b3c342c99409410c2251c3f95a0b761
            GIT_SUBMODULES_RECURSE ON)
        FetchContent_GetProperties(clap_juce_extensions)
        if(NOT clap_juce_extensions_POPULATED)
            FetchContent_Populate(clap_juce_extensions)
        endif()
        set(CLAP_JUCE_EXTENSIONS_DIR ${clap_juce_extensions_SOURCE_DIR})
    endif()
    add_subdirectory(${CLAP_JUCE_EXTENSIONS_DIR} clap_juce_ext_build EXCLUDE_FROM_ALL)
    clap_juce_extensions_plugin(TARGET ClarityXL
        CLAP_ID "com.clarity-audio.easyaudio-lite"
        CLAP_FEATURES audio-effect restoration mastering mixing stereo)
endif()

# Sound processing without parameters or window
set(DSP_CHAIN Source/Enhancer.cpp Source/HarmonicEq.cpp Source/MotionStage.cpp Source/Crossover.cpp Source/Shaper.cpp
    Source/mmc/GainComputer.cpp Source/StereoTools.cpp Source/MidSideEq.cpp Source/AmbienceSide.cpp Source/CharacterChain.cpp)
# The whole plugin: used by the plugin itself and by ClaritySnapshot
set(PLUGIN_SOURCES ${DSP_CHAIN}
    Source/SpectralEngine.cpp Source/Analyzer.cpp Source/Loudness.cpp Source/TruePeakGuard.cpp Source/TransientStage.cpp
    Source/Parameters.cpp Source/Presets.cpp Source/EditHistory.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp
    Source/ui/Theme.cpp Source/ui/Controls.cpp Source/ui/MainView.cpp Source/ui/ResynthStrip.cpp Source/ui/ReductionGraph.cpp
    Source/ui/MotionPanel.cpp Source/ui/ShaperPanel.cpp Source/ui/AnalyzerView.cpp Source/ui/MeterStrip.cpp
    Source/ui/SidePanel.cpp Source/ui/DeClickPanel.cpp Source/ui/PresetBar.cpp Source/ui/HistoryButtons.cpp Source/ui/EqStrip.cpp Source/ui/QualityPopup.cpp)

target_sources(ClarityXL PRIVATE ${PLUGIN_SOURCES})

target_compile_definitions(ClarityXL PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_USE_XRANDR=0
    JUCE_USE_XINERAMA=0
    JUCE_USE_XCURSOR=0
    JUCE_USE_XSHM=0
)

if(UNIX AND NOT APPLE)
    # headless CI/test builds without ALSA/JACK dev packages
    target_compile_definitions(ClarityXL PUBLIC JUCE_ALSA=0 JUCE_JACK=0)
endif()

target_link_libraries(ClarityXL
    PRIVATE
        clarity_math
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

# Offline self-test (no GUI): null test, latency, reduction sanity
option(CLARITY_BUILD_TESTS "Build engine self-test" OFF)
if(CLARITY_BUILD_TESTS)
    if (MSVC)
        add_compile_definitions (_USE_MATH_DEFINES)   # M_PI for the tests
    endif()
    juce_add_console_app(ClarityEngineTest PRODUCT_NAME "ClarityEngineTest")
    target_sources(ClarityEngineTest PRIVATE Source/SpectralEngine.cpp Source/Analyzer.cpp Tests/EngineTest.cpp)
    juce_add_console_app(ClarityEnhanceTest PRODUCT_NAME "ClarityEnhanceTest")
    target_sources(ClarityEnhanceTest PRIVATE ${DSP_CHAIN} Tests/EnhanceTest.cpp)
    target_include_directories(ClarityEnhanceTest PRIVATE Source)
    target_compile_definitions(ClarityEnhanceTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(ClarityEnhanceTest PRIVATE clarity_math juce::juce_dsp juce::juce_core PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(ClarityStereoTest PRODUCT_NAME "ClarityStereoTest")
    target_sources(ClarityStereoTest PRIVATE ${DSP_CHAIN} Tests/StereoTest.cpp)
    target_include_directories(ClarityStereoTest PRIVATE Source)
    target_compile_definitions(ClarityStereoTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(ClarityStereoTest PRIVATE clarity_math juce::juce_dsp juce::juce_core PUBLIC juce::juce_recommended_config_flags)
    target_include_directories(ClarityEngineTest PRIVATE Source)
    target_compile_definitions(ClarityEngineTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(ClarityEngineTest PRIVATE clarity_math juce::juce_dsp juce::juce_core
        PUBLIC juce::juce_recommended_config_flags)

    # 1.4.0: loudness meter + TRANSIENT stage (plain C++, no JUCE)
    add_executable(ClarityHarmonicEqTest Tests/HarmonicEqTest.cpp Source/HarmonicEq.cpp)
    add_executable(ClarityTransientTest Tests/TransientTest.cpp Source/Loudness.cpp Source/TransientStage.cpp)
    target_link_libraries(ClarityTransientTest PRIVATE clarity_math)

    juce_add_console_app(ClarityLatencyProbe PRODUCT_NAME "ClarityLatencyProbe")
    target_sources(ClarityLatencyProbe PRIVATE Source/SpectralEngine.cpp ${DSP_CHAIN} Source/TransientStage.cpp Tests/LatencyProbe.cpp)
    target_include_directories(ClarityLatencyProbe PRIVATE Source)
    target_compile_definitions(ClarityLatencyProbe PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(ClarityLatencyProbe PRIVATE clarity_math juce::juce_dsp juce::juce_core PUBLIC juce::juce_recommended_config_flags)

    juce_add_console_app(ClarityProbe PRODUCT_NAME "ClarityProbe")
    target_sources(ClarityProbe PRIVATE Source/SpectralEngine.cpp Tests/Probe.cpp)
    target_include_directories(ClarityProbe PRIVATE Source)
    target_compile_definitions(ClarityProbe PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(ClarityProbe PRIVATE clarity_math juce::juce_dsp juce::juce_core PUBLIC juce::juce_recommended_config_flags)

    juce_add_gui_app(ClaritySnapshot PRODUCT_NAME "ClaritySnapshot")
    set_target_properties(ClaritySnapshot PROPERTIES WIN32_EXECUTABLE FALSE)   # has main() and prints results
    if (MSVC)
        target_link_options(ClaritySnapshot PRIVATE /STACK:16777216)   # the self-test keeps many processors on the stack (default: 1 MB)
    endif()
    target_sources(ClaritySnapshot PRIVATE ${PLUGIN_SOURCES} Tests/Snapshot.cpp Tests/ProcessorTest.cpp Tests/WindowTest.cpp)
    target_include_directories(ClaritySnapshot PRIVATE Source)
    target_compile_definitions(ClaritySnapshot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_ALSA=0 JUCE_JACK=0
        JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0 JUCE_USE_XSHM=0
        JucePlugin_VersionString="${PROJECT_VERSION}" JucePlugin_Name="EasyAudio" JUCE_STANDALONE_APPLICATION=1 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(ClaritySnapshot PRIVATE clarity_math juce::juce_audio_utils juce::juce_dsp
        PUBLIC juce::juce_recommended_config_flags)
endif()
