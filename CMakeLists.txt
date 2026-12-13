cmake_minimum_required(VERSION 3.22)
project(DonatelloAudioRack VERSION 0.1.0)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")

include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(DonatelloAudioRack
    COMPANY_NAME "Donatello"
    COMPANY_WEBSITE "https://www.angelcano.com"
    BUNDLE_ID "com.donatello.audiorack"
    PLUGIN_MANUFACTURER_CODE Dntl
    PLUGIN_CODE DnRk
    FORMATS VST3 AU Standalone
    PRODUCT_NAME "Donatello Audio Rack"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Dynamics EQ Reverb Delay
    AU_MAIN_TYPE kAudioUnitType_Effect)

target_sources(DonatelloAudioRack PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)
file(GLOB DONATELLO_STICKERS ${CMAKE_CURRENT_SOURCE_DIR}/Resources/stickers/*)
juce_add_binary_data(DonatelloAssets SOURCES ${DONATELLO_STICKERS} Resources/logo.png Resources/header.jpg Resources/bg_classic.jpg Resources/bg_classic_left.png Resources/bg_classic_right.png Resources/bg_kawaii.jpg Resources/bg_kawaii_left.png Resources/bg_kawaii_mid.png Resources/bg_kawaii_badge.png Resources/bg_kawaii_right.png Resources/bg_rock.jpg Resources/bg_rock_left.png Resources/bg_rock_right.png Resources/bg_epic.jpg Resources/bg_epic_left.png Resources/bg_epic_right.png Resources/skin_kawaii_hdr.jpg Resources/skin_kawaii_hdr2.jpg Resources/skin_kawaii_flow.jpg Resources/skin_kawaii_deco.jpg Resources/skin_rock_hdr.jpg Resources/skin_rock_hdr2.jpg Resources/skin_rock_flow.jpg Resources/skin_rock_deco.jpg Resources/skin_epic_hdr.jpg Resources/skin_epic_hdr2.jpg Resources/skin_epic_flow.jpg Resources/skin_epic_deco.jpg)
target_include_directories(DonatelloAudioRack PRIVATE Source)
target_compile_definitions(DonatelloAudioRack PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(DonatelloAudioRack PRIVATE DonatelloAssets juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

# pruebas del motor del rack (sin JUCE)
enable_testing()
add_executable(dsp_tests tests/dsp_tests.cpp)
add_test(NAME dsp_tests COMMAND dsp_tests)
