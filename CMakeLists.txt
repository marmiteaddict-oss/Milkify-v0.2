cmake_minimum_required(VERSION 3.22)

# Link the Visual C++ runtime statically on Windows so the plugin
# runs on any PC without needing extra Microsoft redistributables.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(Milkify VERSION 0.2.0)

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.8
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

# ---- Asset audit -----------------------------------------------------------------------
# JUCE's binary data tool (juceaide) reports ANY failure, such as a missing or unreadable
# file, as just "Unhandled exception" (exit code 1), which hides the real reason.
# So we check every embedded image here, print what we found, and stop with a clear
# message if one is missing, empty or not a real PNG/JPEG.
set(MILKIFY_ASSET_FILES logo.png drop_regular.png drop_chocolate.png drop_strawberry.png about_page.jpg)
message(STATUS "Milkify asset audit (folder: ${CMAKE_CURRENT_SOURCE_DIR}/Assets)")
foreach(asset IN LISTS MILKIFY_ASSET_FILES)
    set(asset_path "${CMAKE_CURRENT_SOURCE_DIR}/Assets/${asset}")
    if(NOT EXISTS "${asset_path}")
        message(FATAL_ERROR "Milkify asset MISSING: ${asset_path}\n"
            "Upload the whole Assets folder (all five images) to the repository, next to CMakeLists.txt.")
    endif()
    file(SIZE "${asset_path}" asset_size)
    file(READ "${asset_path}" asset_magic HEX LIMIT 8)
    file(SHA256 "${asset_path}" asset_hash)
    string(SUBSTRING "${asset_hash}" 0 16 asset_hash_short)
    message(STATUS "  ${asset}: ${asset_size} bytes, first bytes ${asset_magic}, sha256 ${asset_hash_short}...")
    if(asset_size LESS 1000)
        message(FATAL_ERROR "Milkify asset is empty or truncated: ${asset_path} (${asset_size} bytes)")
    endif()
    if(asset MATCHES "\\.png$" AND NOT asset_magic STREQUAL "89504e470d0a1a0a")
        message(FATAL_ERROR "Milkify asset is not a valid PNG file: ${asset_path} (starts with ${asset_magic})")
    endif()
    string(SUBSTRING "${asset_magic}" 0 6 asset_magic_jpg)
    if(asset MATCHES "\\.jpg$" AND NOT asset_magic_jpg STREQUAL "ffd8ff")
        message(FATAL_ERROR "Milkify asset is not a valid JPEG file: ${asset_path} (starts with ${asset_magic})")
    endif()
endforeach()

# Images (logo, flavour drops, About page) are compiled into the plugin
juce_add_binary_data(MilkifyAssets SOURCES
    Assets/logo.png
    Assets/drop_regular.png
    Assets/drop_chocolate.png
    Assets/drop_strawberry.png
    Assets/about_page.jpg)
set_target_properties(MilkifyAssets PROPERTIES POSITION_INDEPENDENT_CODE TRUE)

juce_add_plugin(Milkify
    COMPANY_NAME "Home Studio"
    PLUGIN_MANUFACTURER_CODE Hstd
    PLUGIN_CODE Mlkf
    FORMATS VST3
    PRODUCT_NAME "Milkify"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(Milkify PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginProcessor.h
    Source/PluginEditor.cpp
    Source/PluginEditor.h
    Source/AboutWindow.h)

target_compile_definitions(Milkify PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(Milkify
    PRIVATE
        MilkifyAssets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
