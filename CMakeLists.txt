cmake_minimum_required(VERSION 3.22)

# =============================================================================
#  Raygun AutoTune V2  -  Raygun's Plugins
# =============================================================================
#  Rename the product here. Everything else (window title, header title,
#  bundle names, preset folder) is derived from these values.
set(RAYGUN_PLUGIN_NAME      "Raygun AutoTune V2")
set(RAYGUN_COMPANY_NAME     "Raygun's Plugins")
set(RAYGUN_BUNDLE_ID        "com.raygunsplugins.mk1autotune")
set(RAYGUN_MANUFACTURER_4CC "Rygn")   # exactly 4 chars, at least one upper-case
set(RAYGUN_PLUGIN_4CC       "Rmk1")   # exactly 4 chars, at least one upper-case
set(RAYGUN_VERSION          2.0.0)
# =============================================================================

project(RaygunMK1AutoTune VERSION ${RAYGUN_VERSION} LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")

option(RAYGUN_COPY_AFTER_BUILD "Copy the built plug-ins into the system plug-in folders" OFF)
option(RAYGUN_BUILD_TESTS      "Build the headless DSP test runner" ON)

# ---- JUCE -------------------------------------------------------------------
# Either point RAYGUN_JUCE_DIR at a local JUCE checkout, or let CMake fetch it.
set(RAYGUN_JUCE_DIR "" CACHE PATH "Path to a local JUCE checkout (optional)")

if(RAYGUN_JUCE_DIR)
    add_subdirectory(${RAYGUN_JUCE_DIR} ${CMAKE_BINARY_DIR}/JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.4
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# ---- Plug-in ----------------------------------------------------------------
set(RAYGUN_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND RAYGUN_FORMATS AU)
endif()

juce_add_plugin(RaygunMK1AutoTune
    PRODUCT_NAME                 "${RAYGUN_PLUGIN_NAME}"
    COMPANY_NAME                 "${RAYGUN_COMPANY_NAME}"
    COMPANY_WEBSITE              "https://raygunsplugins.example"
    BUNDLE_ID                    "${RAYGUN_BUNDLE_ID}"
    PLUGIN_MANUFACTURER_CODE     ${RAYGUN_MANUFACTURER_4CC}
    PLUGIN_CODE                  ${RAYGUN_PLUGIN_4CC}
    DESCRIPTION                  "Real-time vocal pitch correction"
    FORMATS                      ${RAYGUN_FORMATS}
    IS_SYNTH                     FALSE
    NEEDS_MIDI_INPUT             TRUE     # MIDI notes can drive the target pitch
    NEEDS_MIDI_OUTPUT            FALSE
    IS_MIDI_EFFECT               FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS  FALSE
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT   "Raygun MK1 AutoTune needs microphone access to tune your voice."
    AU_MAIN_TYPE                 kAudioUnitType_MusicEffect   # effect that accepts MIDI ("aumf")
    VST3_CATEGORIES              Fx "Pitch Shift"
    COPY_PLUGIN_AFTER_BUILD      ${RAYGUN_COPY_AFTER_BUILD})

juce_add_binary_data(RaygunBinaryData
    HEADER_NAME BinaryData.h
    NAMESPACE   BinaryData
    SOURCES
        Resources/Fonts/Montserrat-ExtraLight.ttf
        Resources/Fonts/Montserrat-Light.ttf
        Resources/Fonts/Montserrat-Regular.ttf
        Resources/Fonts/Montserrat-SemiBold.ttf
        Resources/Fonts/PressStart2P-Regular.ttf)

set(RAYGUN_DSP_SOURCES
    Source/DSP/PitchDetector.cpp
    Source/DSP/ScaleQuantizer.cpp
    Source/DSP/PitchCorrector.cpp
    Source/DSP/FormantProcessor.cpp
    Source/DSP/PitchShifter.cpp
    Source/DSP/Vocoder.cpp
    Source/DSP/VocalEngine.cpp)

target_sources(RaygunMK1AutoTune PRIVATE
    ${RAYGUN_DSP_SOURCES}
    Source/Parameters.cpp
    Source/PresetManager.cpp
    Source/FactoryPresets.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/UI/Fonts.cpp
    Source/UI/CustomLookAndFeel.cpp
    Source/UI/KnobComponent.cpp
    Source/UI/Controls.cpp
    Source/UI/HeaderBar.cpp
    Source/UI/PitchHUD.cpp
    Source/UI/VisualizerGL.cpp
    Source/UI/NoteDisplay.cpp
    Source/UI/PianoKeyboard.cpp
    Source/UI/GraphView.cpp
    Source/UI/Overlays.cpp
    Source/UI/SpectrumAnalyser.cpp
    Source/UI/PresetBar.cpp
    Source/UI/ScalePanel.cpp
    Source/UI/EffectsPanel.cpp)

target_include_directories(RaygunMK1AutoTune PRIVATE Source)

target_compile_definitions(RaygunMK1AutoTune PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0)

target_link_libraries(RaygunMK1AutoTune
    PRIVATE
        RaygunBinaryData
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_opengl
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ---- Headless DSP tests -------------------------------------------------------
if(RAYGUN_BUILD_TESTS)
    juce_add_console_app(RaygunDspTests PRODUCT_NAME "RaygunDspTests")
    target_sources(RaygunDspTests PRIVATE Tests/DspTests.cpp ${RAYGUN_DSP_SOURCES})
    target_include_directories(RaygunDspTests PRIVATE Source)
    target_compile_definitions(RaygunDspTests PRIVATE JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0)
    target_link_libraries(RaygunDspTests
        PRIVATE juce::juce_dsp juce::juce_audio_basics
        PUBLIC  juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()
