cmake_minimum_required(VERSION 3.22)

project(AlbiniChain VERSION 1.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Static MSVC runtime -> the VST3 runs on machines without the VC++ redistributable.
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# ---------------------------------------------------------------------------
# JUCE: use ./JUCE if present (CI clones it there), otherwise fetch it.
# ---------------------------------------------------------------------------
set(ALBINI_JUCE_TAG "8.0.15" CACHE STRING "JUCE git tag used when fetching")

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    add_subdirectory(JUCE)
else()
    include(FetchContent)
    message(STATUS "JUCE not found in ./JUCE - fetching ${ALBINI_JUCE_TAG}")
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        ${ALBINI_JUCE_TAG}
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# ---------------------------------------------------------------------------
# Shared settings
# ---------------------------------------------------------------------------
set(ALBINI_DSP_SOURCES
    Source/DSP/AmpStage.cpp
    Source/DSP/CabinetStage.cpp
    Source/DSP/SimpleRoom.cpp
    Source/DSP/ConsoleSaturation.cpp
    Source/DSP/TapeEmulation.cpp)

function(albini_configure target)
    target_include_directories(${target} PRIVATE Source)
    target_compile_definitions(${target}
        PUBLIC
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0
            JUCE_VST3_CAN_REPLACE_VST2=0)
    if(MSVC)
        # Source files are UTF-8 (Polish labels); keep MSVC from guessing a code page.
        target_compile_options(${target} PRIVATE /utf-8)
    endif()
    target_link_libraries(${target}
        PRIVATE
            juce::juce_audio_utils
            juce::juce_dsp
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)
endfunction()

# ---------------------------------------------------------------------------
# 1) Albini Chain
# ---------------------------------------------------------------------------
juce_add_plugin(AlbiniChain
    COMPANY_NAME                "Custom"
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     FALSE
    PLUGIN_MANUFACTURER_CODE    Cust
    PLUGIN_CODE                 Albi
    FORMATS                     VST3
    VST3_CATEGORIES             Fx Distortion
    PRODUCT_NAME                "Albini Chain"
    BUNDLE_ID                   "com.custom.albinichain")

target_sources(AlbiniChain
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        ${ALBINI_DSP_SOURCES})

albini_configure(AlbiniChain)

# ---------------------------------------------------------------------------
# 2) Stonoga x Albini - kanal studyjny (gitara, bas, perkusja, wokal, miks) + kostka Stonoga + auto-miks
# ---------------------------------------------------------------------------
juce_add_plugin(StonogaAlbini
    COMPANY_NAME                "Custom"
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     FALSE
    PLUGIN_MANUFACTURER_CODE    Cust
    PLUGIN_CODE                 StAl
    FORMATS                     VST3 Standalone
    VST3_CATEGORIES             Fx Distortion
    PRODUCT_NAME                "Stonoga x Albini"
    BUNDLE_ID                   "com.custom.stonogaalbini")

target_sources(StonogaAlbini
    PRIVATE
        Source/Combined/CombinedProcessor.cpp
        Source/Combined/CombinedEditor.cpp
        Source/Combined/ChainEngine.cpp
        ${ALBINI_DSP_SOURCES})

albini_configure(StonogaAlbini)

# wbudowane IR kolumn (Jesters Brutal Pack 1.0, CC0 - Resources/IR/LICENSE-IR.md)
file(GLOB ALBINI_IR_FILES "${CMAKE_CURRENT_SOURCE_DIR}/Resources/IR/*.wav")
juce_add_binary_data(AlbiniIRData SOURCES ${ALBINI_IR_FILES})
set_target_properties(AlbiniIRData PROPERTIES POSITION_INDEPENDENT_CODE TRUE)
target_link_libraries(StonogaAlbini PRIVATE AlbiniIRData)
target_compile_definitions(StonogaAlbini PRIVATE ALBINI_HAS_BUNDLED_IR=1)

# ---------------------------------------------------------------------------
# 3) Fundament - basowy tor wzmacniaczy (metal, rock): DI + czysty + brudny wzmacniacz
# ---------------------------------------------------------------------------
juce_add_plugin(Fundament
    COMPANY_NAME                "Custom"
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     FALSE
    PLUGIN_MANUFACTURER_CODE    Cust
    PLUGIN_CODE                 Fdmt
    FORMATS                     VST3 Standalone
    VST3_CATEGORIES             Fx Distortion
    PRODUCT_NAME                "Fundament"
    BUNDLE_ID                   "com.custom.fundament")

target_sources(Fundament
    PRIVATE
        Source/Fundament/FundamentProcessor.cpp
        Source/Fundament/FundamentEditor.cpp)

albini_configure(Fundament)
