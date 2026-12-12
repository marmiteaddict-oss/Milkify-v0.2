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
