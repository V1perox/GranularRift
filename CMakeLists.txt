cmake_minimum_required(VERSION 3.22)

# ---------------------------------------------------------------------------
#  Zmień nazwę wtyczki w jednym miejscu: PLUGIN_NAME / PRODUCT_NAME poniżej.
#  (Jeśli zmienisz PRODUCT_NAME, zaktualizuj też MyAppName w installer.iss)
# ---------------------------------------------------------------------------
project(GranularRift VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.6          # możesz podbić do nowszego taga 8.x
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(JUCE)

# Na macOS możesz dodać AU:  FORMATS VST3 AU Standalone
juce_add_plugin(GranularRift
    COMPANY_NAME                "YourCompany"
    PLUGIN_MANUFACTURER_CODE    Yrco          # 4 znaki, min. 1 wielka litera
    PLUGIN_CODE                 Grft          # 4 znaki, dokładnie 1 wielka litera
    PRODUCT_NAME                "Granular Rift"
    FORMATS                     VST3 Standalone
    VST3_CATEGORIES             Fx Modulation
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    COPY_PLUGIN_AFTER_BUILD     FALSE)         # kopiowanie robi instalator

juce_generate_juce_header(GranularRift)

# Wbudowane fonty (Inter + JetBrains Mono, licencja OFL) - wygladaja tak samo na kazdym komputerze
juce_add_binary_data(RiftAssets SOURCES
    Assets/InterRegular.ttf
    Assets/InterSemiBold.ttf
    Assets/JetBrainsMono.ttf)

target_sources(GranularRift PRIVATE
    Source/GranularEngine.h
    Source/PluginProcessor.h
    Source/PluginProcessor.cpp
    Source/PluginEditor.h
    Source/PluginEditor.cpp)

target_compile_definitions(GranularRift PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(GranularRift
    PRIVATE
        RiftAssets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
