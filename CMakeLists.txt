cmake_minimum_required(VERSION 3.22)

# En macOS: binario universal (Apple Silicon + Intel). Debe ir ANTES de project().
if(APPLE)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Build universal binary on macOS" FORCE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS deployment target" FORCE)
endif()

project(ReverseAndFX VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)

FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.15
    GIT_SHALLOW    TRUE
)

FetchContent_MakeAvailable(JUCE)

# Codigos AU: fabricante y plugin con la PRIMERA letra en mayuscula y el resto en minuscula
# (requisito de Logic/GarageBand). No cambiarlos despues de usar el plugin en proyectos.
juce_add_plugin(ReverseAndFX
    COMPANY_NAME                "JeyB"
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     FALSE
    PLUGIN_MANUFACTURER_CODE    Jeyb
    PLUGIN_CODE                 Rvfx
    BUNDLE_ID                   "com.jeyb.reverseandfx"
    FORMATS                     VST3 AU Standalone
    PRODUCT_NAME                "Reverse and FX"
    VST3_CATEGORIES             "Fx"
    AU_MAIN_TYPE                kAudioUnitType_Effect
)

juce_generate_juce_header(ReverseAndFX)

target_sources(ReverseAndFX
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginProcessor.h
        Source/PluginEditor.cpp
        Source/PluginEditor.h
        Source/DSP/CaptureBuffer.h
        Source/DSP/OnsetDetector.h
        Source/DSP/ImpulseGenerator.h
        Source/DSP/ReverseEngine.cpp
        Source/DSP/ReverseEngine.h
        Source/DSP/StutterEngine.cpp
        Source/DSP/StutterEngine.h
        Source/DSP/WavExporter.h
        Source/UI/Palette.h
        Source/UI/JeyBLookAndFeel.cpp
        Source/UI/JeyBLookAndFeel.h
        Source/UI/Logo.h
        Source/UI/Knob.h
        Source/UI/PillToggle.h
        Source/UI/WaveformDisplay.cpp
        Source/UI/WaveformDisplay.h
        Source/UI/TransportBar.cpp
        Source/UI/TransportBar.h
        Source/UI/SegmentedSelector.h
        Source/UI/ValueChip.h
)

# Source files contain UTF-8 text (accents in the UI): tell MSVC explicitly
if(MSVC)
    target_compile_options(ReverseAndFX PRIVATE /utf-8)
endif()

target_include_directories(ReverseAndFX
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/Source
)

set(FONT_SEMI_PATH  "${CMAKE_CURRENT_SOURCE_DIR}/Resources/Montserrat-SemiBold.ttf")
set(FONT_EXTRA_PATH "${CMAKE_CURRENT_SOURCE_DIR}/Resources/Montserrat-ExtraBoldItalic.ttf")

if(EXISTS "${FONT_SEMI_PATH}" AND EXISTS "${FONT_EXTRA_PATH}")
    juce_add_binary_data(ReverseAndFX_Assets
        SOURCES
            Resources/Montserrat-SemiBold.ttf
            Resources/Montserrat-ExtraBoldItalic.ttf
    )
    target_link_libraries(ReverseAndFX PRIVATE ReverseAndFX_Assets)
    target_compile_definitions(ReverseAndFX PRIVATE HAS_EMBEDDED_MONTSERRAT=1)
else()
    target_compile_definitions(ReverseAndFX PRIVATE HAS_EMBEDDED_MONTSERRAT=0)
endif()

target_compile_definitions(ReverseAndFX
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_USE_FLAC=1
        JUCE_USE_MP3AUDIOFORMAT=1
        JUCE_DISPLAY_SPLASH_SCREEN=0
)

target_link_libraries(ReverseAndFX
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)
