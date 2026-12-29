cmake_minimum_required(VERSION 3.22)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version") # before project(), or the newest macOS wins
project(Windscale VERSION 0.2.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()
if(MSVC)
    add_compile_options(/utf-8)
endif()

set(WINDSCALE_JUCE_PATH "" CACHE PATH "Path to a JUCE checkout (optional; otherwise 8.0.9 is fetched)")
set(WINDSCALE_CLAP_PATH "" CACHE PATH "Path to a clap-juce-extensions checkout (optional; otherwise the pinned commit is fetched)")
option(WINDSCALE_INSTALL "Copy the plug-ins to ~/Library after a build" OFF)
option(WINDSCALE_LTO "Link-time optimisation, for release builds" OFF)
if(WINDSCALE_JUCE_PATH)
    add_subdirectory("${WINDSCALE_JUCE_PATH}" juce EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.9 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()
if(WINDSCALE_CLAP_PATH)
    add_subdirectory("${WINDSCALE_CLAP_PATH}" clap-juce-extensions EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(clap-juce-extensions GIT_REPOSITORY https://github.com/free-audio/clap-juce-extensions.git GIT_TAG 7adee3a1bd4684d4caa5601100e364abccff4b4d)
    FetchContent_MakeAvailable(clap-juce-extensions)
endif()

juce_add_binary_data(WindscaleAssets HEADER_NAME WindscaleAssets.h NAMESPACE WindscaleAssets SOURCES
    assets/HankenGrotesk-Regular.ttf assets/HankenGrotesk-SemiBold.ttf)
set_target_properties(WindscaleAssets PROPERTIES POSITION_INDEPENDENT_CODE ON)

# Two plug-ins share one processor, because hosts disagree about what a chord tool is:
#   Windscale          an instrument with MIDI out (VST3, AU, Standalone): Ableton, Cubase, FL, Reaper, Bitwig
#   Windscale MIDI FX  a MIDI effect (AU): Logic and MainStage. Not VST3: Live lists VST3 MIDI effects as audio effects.
# PLUGIN_CODE, PLUGIN_MANUFACTURER_CODE and BUNDLE_ID never change, even in a rename: projects find the plug-in by them.
function(windscale_plugin target product code midiFx formats)
    if(midiFx)
        set(kind IS_SYNTH FALSE IS_MIDI_EFFECT TRUE AU_MAIN_TYPE kAudioUnitType_MIDIProcessor)
    else()
        set(kind IS_SYNTH TRUE IS_MIDI_EFFECT FALSE AU_MAIN_TYPE kAudioUnitType_MusicDevice VST3_CATEGORIES Instrument Generator)
    endif()
    string(TOLOWER ${target} lower)
    juce_add_plugin(${target}
        PRODUCT_NAME "${product}"
        COMPANY_NAME "Fintonlabs"
        COMPANY_WEBSITE "https://fintonlabs.com"
        BUNDLE_ID "com.fintonlabs.${lower}"
        PLUGIN_MANUFACTURER_CODE Fntl
        PLUGIN_CODE ${code}
        FORMATS ${formats}
        NEEDS_MIDI_INPUT TRUE
        NEEDS_MIDI_OUTPUT TRUE
        EDITOR_WANTS_KEYBOARD_FOCUS TRUE
        ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/assets/icon.png"
        COPY_PLUGIN_AFTER_BUILD ${WINDSCALE_INSTALL}
        ${kind})
    target_sources(${target} PRIVATE plugin/Processor.cpp plugin/Editor.cpp)
    if(APPLE)
        target_sources(${target} PRIVATE plugin/ReduceMotion.mm)
    endif()
    target_include_directories(${target} PUBLIC core plugin)
    target_compile_definitions(${target} PUBLIC
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0
        WINDSCALE_MIDI_FX=$<BOOL:${midiFx}>)
    target_link_libraries(${target}
        PRIVATE WindscaleAssets juce::juce_audio_utils
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
    if(WINDSCALE_LTO)
        target_link_libraries(${target} PUBLIC juce::juce_recommended_lto_flags)
    endif()
endfunction()

set(WINDSCALE_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND WINDSCALE_FORMATS AU)
endif()
windscale_plugin(Windscale "Windscale" Wnds FALSE "${WINDSCALE_FORMATS}")
if(APPLE)
    windscale_plugin(WindscaleFX "Windscale MIDI FX" Wndx TRUE "AU")
endif()
clap_juce_extensions_plugin(TARGET Windscale CLAP_ID "com.fintonlabs.windscale" CLAP_FEATURES instrument note-effect)

enable_testing()
add_executable(windscale_engine_tests tests/engine_tests.cpp)
target_include_directories(windscale_engine_tests PRIVATE core)
add_test(NAME engine COMMAND windscale_engine_tests)
juce_add_console_app(windscale_plugin_tests PRODUCT_NAME "windscale_plugin_tests")
target_sources(windscale_plugin_tests PRIVATE tests/plugin_tests.cpp)
target_link_libraries(windscale_plugin_tests PRIVATE Windscale WindscaleAssets juce::juce_audio_utils)
add_test(NAME plugin COMMAND windscale_plugin_tests)
