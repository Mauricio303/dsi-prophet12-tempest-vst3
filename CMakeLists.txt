cmake_minimum_required(VERSION 3.22)
project(DSIVst3Suite VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Static MSVC runtime on Windows 10 so VST3 plugins need ZERO external vcruntime DLLs in Ableton Live 11
if (MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.4
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(JUCE)

# =============================================================================
# 1. PROPHET 12 GUY J (12-Voice Hybrid Synth VST3 — 112 Presets)
# =============================================================================
juce_add_plugin(Prophet12GuyJ
    COMPANY_NAME "DSI Tribute Suite"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE DsiT
    PLUGIN_CODE P12g
    FORMATS VST3 Standalone
    PRODUCT_NAME "Prophet12GuyJ"
)

target_sources(Prophet12GuyJ PRIVATE
    src/prophet12/Prophet12Plugin.cpp
    src/prophet12/Prophet12Plugin.h
    src/prophet12/Prophet12DSP.h
    src/prophet12/Prophet12Presets.h
    src/prophet12/Prophet12Editor.h
)

target_compile_definitions(Prophet12GuyJ PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(Prophet12GuyJ PRIVATE
    juce::juce_audio_utils
    juce::juce_gui_extra
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)

# =============================================================================
# 2. DSI TEMPEST ANALOG (6-Voice Analog Drum Machine VST3 — 8 Beats)
# =============================================================================
juce_add_plugin(TempestAnalog
    COMPANY_NAME "DSI Tribute Suite"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE DsiT
    PLUGIN_CODE Tmps
    FORMATS VST3 Standalone
    PRODUCT_NAME "TempestAnalog"
)

target_sources(TempestAnalog PRIVATE
    src/tempest/TempestPlugin.cpp
    src/tempest/TempestPlugin.h
    src/tempest/TempestDSP.h
    src/tempest/TempestEditor.h
)

target_compile_definitions(TempestAnalog PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(TempestAnalog PRIVATE
    juce::juce_audio_utils
    juce::juce_gui_extra
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)
