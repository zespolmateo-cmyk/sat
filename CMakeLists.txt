cmake_minimum_required(VERSION 3.22)

project(MateoSaturationPro VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Statyczny runtime MSVC - wtyczka nie wymaga instalowania Visual C++ Redistributable
if (MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# JUCE: lokalna kopia (opcjonalnie) albo automatyczne pobranie z GitHuba
set(JUCE_LOCAL_PATH "" CACHE PATH "Optional path to a local JUCE checkout")

if (JUCE_LOCAL_PATH)
    add_subdirectory(${JUCE_LOCAL_PATH} juce_build)
else()
    include(FetchContent)
    FetchContent_Declare(
        JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.9
        GIT_SHALLOW    TRUE
    )
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(MateoSaturationPro
    COMPANY_NAME                "Mateo"
    COMPANY_WEBSITE             ""
    PRODUCT_NAME                "Mateo Saturation Pro"
    PLUGIN_MANUFACTURER_CODE    Mteo
    PLUGIN_CODE                 MSat
    BUNDLE_ID                   com.mateo.saturationpro
    DESCRIPTION                 "Multiband creamy saturation with modulation"
    FORMATS                     VST3 Standalone
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            TRUE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    VST3_CATEGORIES             Fx Distortion
    COPY_PLUGIN_AFTER_BUILD     FALSE
)

target_sources(MateoSaturationPro PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/Common/ParamTable.cpp
    Source/Common/ModState.cpp
    Source/DSP/StyleCore.cpp
    Source/DSP/Crossover.cpp
    Source/DSP/BandProcessor.cpp
    Source/DSP/ModEngine.cpp
    Source/DSP/SatEngine.cpp
    Source/AI/AIAnalyzer.cpp
    Source/AI/SatAI.cpp
    Source/Presets/PresetManager.cpp
    Source/GUI/Theme.cpp
    Source/GUI/SatLookAndFeel.cpp
    Source/GUI/Controls.cpp
    Source/GUI/BandDisplay.cpp
    Source/GUI/BandPanel.cpp
    Source/GUI/ModSection.cpp
    Source/GUI/AIPanel.cpp
)

target_include_directories(MateoSaturationPro PRIVATE Source)

target_compile_definitions(MateoSaturationPro PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0
)

if (MSVC)
    target_compile_options(MateoSaturationPro PRIVATE /utf-8 /MP)
endif()

target_link_libraries(MateoSaturationPro
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_opengl
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)
