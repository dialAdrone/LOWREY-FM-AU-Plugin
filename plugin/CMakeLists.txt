# Lowrey FM as an Audio Unit, a VST3 and a standalone app (Mac), and a VST3 and a standalone app (Windows).
# GitHub builds them: see .github/workflows/plugin.yml. By hand, on a Mac:
#   cmake -S plugin -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"
#   cmake --build build --config Release
# On Windows (Visual Studio 2022, with its clang tools):
#   cmake -S plugin -B build -G "Visual Studio 17 2022" -A x64 -T ClangCL
#   cmake --build build --config Release
cmake_minimum_required (VERSION 3.22)
project (LowreyFM VERSION 1.4.0 LANGUAGES C CXX)
set (CMAKE_CXX_STANDARD 17)

include (FetchContent)
if (DEFINED JUCE_DIR)
    add_subdirectory (${JUCE_DIR} juce)
else ()
    FetchContent_Declare (JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable (JUCE)
endif ()

# the firmware: main.c (from the repository's main folder) as a library each instance loads its own copy of
add_library (LowreyFirmware SHARED firmware/fw_plugin.c)
target_include_directories (LowreyFirmware PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/..)
if (MSVC)
    target_compile_options (LowreyFirmware PRIVATE /O2 /w)
    set (LFM_FW_SUFFIX ".dll")
else ()
    target_compile_options (LowreyFirmware PRIVATE -O2 -w)
    set (LFM_FW_SUFFIX ".dylib")
endif ()
set_target_properties (LowreyFirmware PROPERTIES PREFIX "" OUTPUT_NAME "LowreyFirmware" SUFFIX "${LFM_FW_SUFFIX}"
                       C_VISIBILITY_PRESET hidden)
if (UNIX AND NOT APPLE)
    target_link_libraries (LowreyFirmware PRIVATE m)
endif ()

if (APPLE)
    set (LFM_FORMATS AU VST3 Standalone)
elseif (WIN32)
    set (LFM_FORMATS VST3 Standalone)
else ()
    set (LFM_FORMATS Standalone)      # (a quick check on Linux)
endif ()

juce_add_plugin (LowreyFM
    COMPANY_NAME "dialAdrone"
    BUNDLE_ID "com.dialadrone.lowreyfm"
    PLUGIN_MANUFACTURER_CODE Dlad
    PLUGIN_CODE Lwfm
    FORMATS ${LFM_FORMATS}
    PRODUCT_NAME "Lowrey FM"
    DESCRIPTION "A Lowrey home organ, from the Lowrey FM firmware for the M-VAVE FM-1"
    IS_SYNTH TRUE
    VST3_CATEGORIES Instrument Synth
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    AU_MAIN_TYPE kAudioUnitType_MusicDevice)

target_sources (LowreyFM PRIVATE src/PluginProcessor.cpp src/PluginEditor.cpp src/FirmwareHost.cpp)
target_compile_definitions (LowreyFM PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries (LowreyFM
    PRIVATE juce::juce_audio_utils juce::juce_audio_processors
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
if (UNIX AND NOT APPLE)
    target_link_libraries (LowreyFM PRIVATE dl)
endif ()
add_dependencies (LowreyFM LowreyFirmware)

# the firmware library goes inside each bundle, in Contents/Resources (Mac), or beside the plugin's own file (Windows)
if (WIN32)
    foreach (fmt IN LISTS LFM_FORMATS)
        add_custom_command (TARGET LowreyFM_${fmt} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy "$<TARGET_FILE:LowreyFirmware>" "$<TARGET_FILE_DIR:LowreyFM_${fmt}>/LowreyFirmware.dll")
    endforeach ()
endif ()
if (APPLE)
    foreach (fmt IN LISTS LFM_FORMATS)
        add_custom_command (TARGET LowreyFM_${fmt} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_BUNDLE_CONTENT_DIR:LowreyFM_${fmt}>/Resources"
            COMMAND ${CMAKE_COMMAND} -E copy "$<TARGET_FILE:LowreyFirmware>" "$<TARGET_BUNDLE_CONTENT_DIR:LowreyFM_${fmt}>/Resources/LowreyFirmware.dylib")
    endforeach ()
endif ()
