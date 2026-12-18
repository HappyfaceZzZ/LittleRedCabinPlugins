cmake_minimum_required(VERSION 3.22)

# Little Red Cabin effects: shared foundation + Krusning (the chorus plugin; code names stay "Chorus") + Eko (the delay plugin; code names stay "Delay")
# + Brasa (the saturator plugin; code names stay "Saturator")
# + Norrsken (the reverb plugin; code names stay "Reverb").
# FLORA (the modular host) will be added to this project later; see Flora/README.md.
project(LittleRedCabinEffects VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(LRC_BUILD_TESTS "Build the test programs" OFF)
option(LRC_BUILD_PLUGINS "Build the JUCE plugins (needs JUCE)" ON)
option(LRC_COPY_AFTER_BUILD "Copy the VST3 to the system VST3 folder (needs admin on Windows)" OFF)

# ---------------------------------------------------------------------------
# Framework-independent DSP (no JUCE). Used by the plugins, the tests and,
# later, FLORA.
# ---------------------------------------------------------------------------
add_library(lrc_chorus_dsp STATIC
    Effects/Chorus/ChorusProcessor.cpp)
target_include_directories(lrc_chorus_dsp PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(lrc_chorus_dsp PUBLIC cxx_std_20)
set_target_properties(lrc_chorus_dsp PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(MSVC)
    target_compile_options(lrc_chorus_dsp PRIVATE /W4 /fp:fast /O2)
else()
    target_compile_options(lrc_chorus_dsp PRIVATE -Wall -Wextra -O2)
endif()

add_library(lrc_delay_dsp STATIC
    Effects/Delay/DelayProcessor.cpp)
target_include_directories(lrc_delay_dsp PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(lrc_delay_dsp PUBLIC cxx_std_20)
set_target_properties(lrc_delay_dsp PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(MSVC)
    target_compile_options(lrc_delay_dsp PRIVATE /W4 /fp:fast /O2)
else()
    target_compile_options(lrc_delay_dsp PRIVATE -Wall -Wextra -O2)
endif()

add_library(lrc_saturator_dsp STATIC
    Effects/Saturator/SaturatorProcessor.cpp)
target_include_directories(lrc_saturator_dsp PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(lrc_saturator_dsp PUBLIC cxx_std_20)
set_target_properties(lrc_saturator_dsp PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(MSVC)
    target_compile_options(lrc_saturator_dsp PRIVATE /W4 /fp:fast /O2)
else()
    target_compile_options(lrc_saturator_dsp PRIVATE -Wall -Wextra -O2)
endif()

add_library(lrc_reverb_dsp STATIC
    Effects/Reverb/ReverbProcessor.cpp)
target_include_directories(lrc_reverb_dsp PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(lrc_reverb_dsp PUBLIC cxx_std_20)
set_target_properties(lrc_reverb_dsp PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(MSVC)
    target_compile_options(lrc_reverb_dsp PRIVATE /W4 /fp:fast /O2)
else()
    target_compile_options(lrc_reverb_dsp PRIVATE -Wall -Wextra -O2)
endif()

if(LRC_BUILD_TESTS)
    add_executable(ChorusDspTest Tests/ChorusDspTest.cpp)
    target_link_libraries(ChorusDspTest PRIVATE lrc_chorus_dsp)
    add_executable(DelayDspTest Tests/DelayDspTest.cpp)
    target_link_libraries(DelayDspTest PRIVATE lrc_delay_dsp)
    add_executable(SaturatorDspTest Tests/SaturatorDspTest.cpp)
    target_link_libraries(SaturatorDspTest PRIVATE lrc_saturator_dsp)
    add_executable(ReverbDspTest Tests/ReverbDspTest.cpp)
    target_link_libraries(ReverbDspTest PRIVATE lrc_reverb_dsp)
    if(MSVC)
        target_compile_options(ChorusDspTest PRIVATE /W4)
        target_compile_options(DelayDspTest PRIVATE /W4)
        target_compile_options(SaturatorDspTest PRIVATE /W4)
        target_compile_options(ReverbDspTest PRIVATE /W4)
    endif()
endif()

if(NOT LRC_BUILD_PLUGINS)
    return()
endif()

# ---------------------------------------------------------------------------
# JUCE: a local checkout if JUCE_DIR is given, otherwise fetched from GitHub
#   cmake -B build -DJUCE_DIR=C:/path/to/JUCE
# ---------------------------------------------------------------------------
set(JUCE_DIR "" CACHE PATH "Path to an existing JUCE checkout (optional)")
if(JUCE_DIR)
    add_subdirectory(${JUCE_DIR} ${CMAKE_BINARY_DIR}/JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.18-security
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# Embedded fonts (Inter + JetBrains Mono, SIL OFL) shared by all Little Red Cabin UIs
juce_add_binary_data(LrcFonts
    HEADER_NAME LrcFonts.h
    NAMESPACE LrcFonts
    SOURCES
        Shared/Resources/fonts/Inter-Regular.otf
        Shared/Resources/fonts/Inter-Medium.otf
        Shared/Resources/fonts/Inter-SemiBold.otf
        Shared/Resources/fonts/JetBrainsMono-Regular.ttf
        Shared/Resources/fonts/JetBrainsMono-Bold.ttf
        Shared/Resources/fonts/DMSans-Regular.ttf
        Shared/Resources/fonts/DMSans-Bold.ttf)
set_target_properties(LrcFonts PROPERTIES POSITION_INDEPENDENT_CODE ON)

# Brand artwork: the logo (Logo B, SVG: three leaves around the cabin + "LITTLE RED CABIN";
# its text colour is swapped when drawn), and the older wordmark and icon (black on
# transparent, tinted when drawn). The delivered sets are in Shared/Resources/brand/source.
# Plus the mode pictures of the effects' mode columns (SVG, 200 x 200 viewBox).
juce_add_binary_data(LrcBrand
    HEADER_NAME LrcBrand.h
    NAMESPACE LrcBrand
    SOURCES
        Shared/Resources/brand/lrc-logo.svg
        Shared/Resources/brand/lrc-wordmark.png
        Shared/Resources/brand/lrc-icon.png
        Shared/Resources/modes/krusning-classic.svg
        Shared/Resources/modes/krusning-ensemble.svg
        Shared/Resources/modes/krusning-dimension.svg
        Shared/Resources/modes/eko-tape.svg
        Shared/Resources/modes/eko-digital.svg
        Shared/Resources/modes/eko-diffuse.svg
        Shared/Resources/modes/brasa-tape.svg
        Shared/Resources/modes/brasa-tube.svg
        Shared/Resources/modes/brasa-iron.svg
        Shared/Resources/modes/brasa-clip.svg
        Shared/Resources/modes/brasa-phone.svg
        Shared/Resources/modes/brasa-saw.svg
        Shared/Resources/modes/norrsken-shimmer.svg
        Shared/Resources/modes/norrsken-bloom.svg
        Shared/Resources/modes/norrsken-cloud.svg
        Shared/Resources/modes/norrsken-chorale.svg
        Shared/Resources/modes/norrsken-swell.svg
        Shared/Resources/modes/norrsken-echo.svg)
set_target_properties(LrcBrand PROPERTIES POSITION_INDEPENDENT_CODE ON)

# Shared JUCE-side sources (UI components, presets) and the Chorus UI. Listed once
# so every plugin / tool that needs them compiles the same files.
set(LRC_SHARED_JUCE_SOURCES
    Shared/UI/FocusBandStrip.cpp
    Shared/UI/RotaryKnob.cpp
    Shared/UI/Controls.cpp
    Shared/UI/LevelMeter.cpp
    Shared/UI/PluginHeader.cpp
    Shared/UI/PluginFooter.cpp
    Shared/UI/RandomizeControl.cpp
    Shared/UI/ModeColumn.cpp
    Shared/Presets/PresetManager.cpp
    Shared/Plugin/EffectAudioProcessor.cpp
    Shared/Plugin/EffectPluginEditor.cpp)

set(LRC_CHORUS_UI_SOURCES
    Effects/Chorus/ChorusVisualizer.cpp
    Effects/Chorus/ChorusEditor.cpp
    Effects/Chorus/ChorusCompactEditor.cpp)

# ---------------------------------------------------------------------------
# Chorus plugin
# The plugin / manufacturer codes and the bundle id identify the plugin in saved
# projects: never change them once released.
# ---------------------------------------------------------------------------
juce_add_plugin(LRCChorus
    COMPANY_NAME                "Little Red Cabin"
    BUNDLE_ID                   com.LittleRedCabin.Chorus
    PLUGIN_MANUFACTURER_CODE    Rsms
    PLUGIN_CODE                 LcCh
    FORMATS                     VST3 Standalone
    PRODUCT_NAME                "Krusning"
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    VST3_CATEGORIES             Fx Modulation
    COPY_PLUGIN_AFTER_BUILD     ${LRC_COPY_AFTER_BUILD})

target_sources(LRCChorus PRIVATE
    Plugins/Chorus/PluginProcessor.cpp
    ${LRC_SHARED_JUCE_SOURCES}
    ${LRC_CHORUS_UI_SOURCES})

target_include_directories(LRCChorus PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

target_compile_definitions(LRCChorus PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(LRCChorus
    PUBLIC
        LrcFonts
        LrcBrand
        lrc_chorus_dsp
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(LRC_BUILD_TESTS)
    # Plugin-level tests (presets, randomizer, undo, A/B, state, editors)
    add_executable(ChorusPluginTest Tests/ChorusPluginTest.cpp)
    target_include_directories(ChorusPluginTest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} $<TARGET_PROPERTY:LRCChorus,INCLUDE_DIRECTORIES>)
    target_compile_definitions(ChorusPluginTest PRIVATE $<TARGET_PROPERTY:LRCChorus,COMPILE_DEFINITIONS>)
    target_compile_features(ChorusPluginTest PRIVATE cxx_std_20)
    target_link_libraries(ChorusPluginTest PRIVATE LRCChorus)

    # Renders the expanded and compact editors to PNG
    add_executable(ChorusScreenshots Tests/ChorusScreenshots.cpp)
    target_include_directories(ChorusScreenshots PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} $<TARGET_PROPERTY:LRCChorus,INCLUDE_DIRECTORIES>)
    target_compile_definitions(ChorusScreenshots PRIVATE $<TARGET_PROPERTY:LRCChorus,COMPILE_DEFINITIONS>)
    target_compile_features(ChorusScreenshots PRIVATE cxx_std_20)
    target_link_libraries(ChorusScreenshots PRIVATE LRCChorus)

    # Loads the built VST3 like a DAW and validates it (pluginval-style checks)
    juce_add_console_app(LrcHostTest PRODUCT_NAME "LrcHostTest")
    target_sources(LrcHostTest PRIVATE Tests/HostTest.cpp)
    target_compile_definitions(LrcHostTest PRIVATE
        JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(LrcHostTest PRIVATE
        juce::juce_audio_processors juce::juce_audio_formats
        juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

    # Measures any VST3 effect with a test signal (comparison with reference plugins)
    juce_add_console_app(LrcMeasure PRODUCT_NAME "LrcMeasure")
    target_sources(LrcMeasure PRIVATE Tests/PluginMeasure.cpp)
    target_compile_definitions(LrcMeasure PRIVATE
        JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(LrcMeasure PRIVATE
        juce::juce_audio_processors juce::juce_audio_formats
        juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()

set(LRC_DELAY_UI_SOURCES
    Effects/Delay/DelayVisualizer.cpp
    Effects/Delay/LoopFilterView.cpp
    Effects/Delay/DelayEditor.cpp
    Effects/Delay/DelayCompactEditor.cpp)

# ---------------------------------------------------------------------------
# Eko (delay) plugin. The product name is Eko; code names stay "Delay".
# The plugin / manufacturer codes and the bundle id identify the plugin in saved
# projects: never change them once released.
# ---------------------------------------------------------------------------
juce_add_plugin(LRCDelay
    COMPANY_NAME                "Little Red Cabin"
    BUNDLE_ID                   com.LittleRedCabin.Delay
    PLUGIN_MANUFACTURER_CODE    Rsms
    PLUGIN_CODE                 LcDl
    FORMATS                     VST3 Standalone
    PRODUCT_NAME                "Eko"
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    VST3_CATEGORIES             Fx Delay
    COPY_PLUGIN_AFTER_BUILD     ${LRC_COPY_AFTER_BUILD})

target_sources(LRCDelay PRIVATE
    Plugins/Delay/PluginProcessor.cpp
    ${LRC_SHARED_JUCE_SOURCES}
    ${LRC_DELAY_UI_SOURCES})

target_include_directories(LRCDelay PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

target_compile_definitions(LRCDelay PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(LRCDelay
    PUBLIC
        LrcFonts
        LrcBrand
        lrc_delay_dsp
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(LRC_BUILD_TESTS)
    add_executable(DelayPluginTest Tests/DelayPluginTest.cpp)
    target_include_directories(DelayPluginTest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} $<TARGET_PROPERTY:LRCDelay,INCLUDE_DIRECTORIES>)
    target_compile_definitions(DelayPluginTest PRIVATE $<TARGET_PROPERTY:LRCDelay,COMPILE_DEFINITIONS>)
    target_compile_features(DelayPluginTest PRIVATE cxx_std_20)
    target_link_libraries(DelayPluginTest PRIVATE LRCDelay)

    add_executable(DelayScreenshots Tests/DelayScreenshots.cpp)
    target_include_directories(DelayScreenshots PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} $<TARGET_PROPERTY:LRCDelay,INCLUDE_DIRECTORIES>)
    target_compile_definitions(DelayScreenshots PRIVATE $<TARGET_PROPERTY:LRCDelay,COMPILE_DEFINITIONS>)
    target_compile_features(DelayScreenshots PRIVATE cxx_std_20)
    target_link_libraries(DelayScreenshots PRIVATE LRCDelay)
endif()

set(LRC_SATURATOR_UI_SOURCES
    Effects/Saturator/SaturatorVisualizer.cpp
    Effects/Saturator/SaturatorEditor.cpp)

# ---------------------------------------------------------------------------
# Brasa (saturator) plugin. The product name is Brasa; code names stay "Saturator".
# The plugin / manufacturer codes and the bundle id identify the plugin in saved
# projects: never change them once released.
# ---------------------------------------------------------------------------
juce_add_plugin(LRCSaturator
    COMPANY_NAME                "Little Red Cabin"
    BUNDLE_ID                   com.LittleRedCabin.Saturator
    PLUGIN_MANUFACTURER_CODE    Rsms
    PLUGIN_CODE                 LcSt
    FORMATS                     VST3 Standalone
    PRODUCT_NAME                "Brasa"
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    VST3_CATEGORIES             Fx Distortion
    COPY_PLUGIN_AFTER_BUILD     ${LRC_COPY_AFTER_BUILD})

target_sources(LRCSaturator PRIVATE
    Plugins/Saturator/PluginProcessor.cpp
    ${LRC_SHARED_JUCE_SOURCES}
    ${LRC_SATURATOR_UI_SOURCES})

target_include_directories(LRCSaturator PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

target_compile_definitions(LRCSaturator PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(LRCSaturator
    PUBLIC
        LrcFonts
        LrcBrand
        lrc_saturator_dsp
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(LRC_BUILD_TESTS)
    add_executable(SaturatorPluginTest Tests/SaturatorPluginTest.cpp)
    target_include_directories(SaturatorPluginTest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} $<TARGET_PROPERTY:LRCSaturator,INCLUDE_DIRECTORIES>)
    target_compile_definitions(SaturatorPluginTest PRIVATE $<TARGET_PROPERTY:LRCSaturator,COMPILE_DEFINITIONS>)
    target_compile_features(SaturatorPluginTest PRIVATE cxx_std_20)
    target_link_libraries(SaturatorPluginTest PRIVATE LRCSaturator)

    add_executable(SaturatorScreenshots Tests/SaturatorScreenshots.cpp)
    target_include_directories(SaturatorScreenshots PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} $<TARGET_PROPERTY:LRCSaturator,INCLUDE_DIRECTORIES>)
    target_compile_definitions(SaturatorScreenshots PRIVATE $<TARGET_PROPERTY:LRCSaturator,COMPILE_DEFINITIONS>)
    target_compile_features(SaturatorScreenshots PRIVATE cxx_std_20)
    target_link_libraries(SaturatorScreenshots PRIVATE LRCSaturator)
endif()

set(LRC_REVERB_UI_SOURCES
    Effects/Reverb/ReverbVisualizer.cpp
    Effects/Reverb/ReverbSky.cpp
    Effects/Reverb/ReverbEditor.cpp)

# ---------------------------------------------------------------------------
# Norrsken (reverb) plugin. The product name is Norrsken; code names stay "Reverb".
# The plugin / manufacturer codes and the bundle id identify the plugin in saved
# projects: never change them once released.
# ---------------------------------------------------------------------------
juce_add_plugin(LRCReverb
    COMPANY_NAME                "Little Red Cabin"
    BUNDLE_ID                   com.LittleRedCabin.Reverb
    PLUGIN_MANUFACTURER_CODE    Rsms
    PLUGIN_CODE                 LcRv
    FORMATS                     VST3 Standalone
    PRODUCT_NAME                "Norrsken"
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    VST3_CATEGORIES             Fx Reverb
    COPY_PLUGIN_AFTER_BUILD     ${LRC_COPY_AFTER_BUILD})

target_sources(LRCReverb PRIVATE
    Plugins/Reverb/PluginProcessor.cpp
    ${LRC_SHARED_JUCE_SOURCES}
    ${LRC_REVERB_UI_SOURCES})

target_include_directories(LRCReverb PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

target_compile_definitions(LRCReverb PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(LRCReverb
    PUBLIC
        LrcFonts
        LrcBrand
        lrc_reverb_dsp
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(LRC_BUILD_TESTS)
    add_executable(ReverbPluginTest Tests/ReverbPluginTest.cpp)
    target_include_directories(ReverbPluginTest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} $<TARGET_PROPERTY:LRCReverb,INCLUDE_DIRECTORIES>)
    target_compile_definitions(ReverbPluginTest PRIVATE $<TARGET_PROPERTY:LRCReverb,COMPILE_DEFINITIONS>)
    target_compile_features(ReverbPluginTest PRIVATE cxx_std_20)
    target_link_libraries(ReverbPluginTest PRIVATE LRCReverb)

    add_executable(ReverbScreenshots Tests/ReverbScreenshots.cpp)
    target_include_directories(ReverbScreenshots PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} $<TARGET_PROPERTY:LRCReverb,INCLUDE_DIRECTORIES>)
    target_compile_definitions(ReverbScreenshots PRIVATE $<TARGET_PROPERTY:LRCReverb,COMPILE_DEFINITIONS>)
    target_compile_features(ReverbScreenshots PRIVATE cxx_std_20)
    target_link_libraries(ReverbScreenshots PRIVATE LRCReverb)
endif()
