cmake_minimum_required(VERSION 3.24)

if(NOT CMAKE_OSX_DEPLOYMENT_TARGET)
    set(CMAKE_OSX_DEPLOYMENT_TARGET 13.0 CACHE STRING "Minimum macOS deployment target")
endif()

project(CueReel VERSION 0.1.0 LANGUAGES C CXX)

if(NOT APPLE)
    message(FATAL_ERROR "Cue Reel v1 targets macOS only.")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

list(APPEND CMAKE_MODULE_PATH ${CMAKE_SOURCE_DIR}/cmake)

include(cmake/FetchJUCE.cmake)
include(cmake/FetchFFmpeg.cmake)
include(cmake/CompilerWarnings.cmake)

# Poppins (SIL Open Font License - see Assets/Fonts/OFL.txt), embedded so the UI doesn't depend
# on the font being installed on the host system. Loaded at runtime via Source/UI/Fonts.h.
juce_add_binary_data(CueReelFonts SOURCES
    Assets/Fonts/PoppinsRegular.ttf
    Assets/Fonts/PoppinsMedium.ttf
    Assets/Fonts/PoppinsSemiBold.ttf
    Assets/Fonts/PoppinsBold.ttf
)

juce_add_plugin(CueReel
    COMPANY_NAME                  "Tattsat Audio"
    BUNDLE_ID                     "com.tattsataudio.cuereel"
    PLUGIN_MANUFACTURER_CODE      Ttst
    PLUGIN_CODE                   Cure
    FORMATS                       VST3 AU Standalone
    PRODUCT_NAME                  "Cue Reel"
    COMPANY_COPYRIGHT              "Tattsat Audio"
    IS_SYNTH                      TRUE
    NEEDS_MIDI_INPUT              FALSE
    NEEDS_MIDI_OUTPUT             FALSE
    IS_MIDI_EFFECT                FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS   TRUE
    COPY_PLUGIN_AFTER_BUILD       TRUE
    VST3_CATEGORIES               Instrument Generator
    AU_MAIN_TYPE                  kAudioUnitType_MusicDevice
)

target_sources(CueReel PRIVATE
    Source/Plugin/PluginProcessor.cpp
    Source/Plugin/PluginEditor.cpp
    Source/VideoEngine/VideoDecoder.cpp
    Source/VideoEngine/VideoEngine.cpp
    Source/VideoEngine/FrameCache.cpp
    Source/VideoEngine/ThumbnailGenerator.cpp
    Source/EditModel/ClipTimeline.cpp
    Source/EditModel/DisplaySettings.cpp
    Source/UI/PlayerView.cpp
    Source/UI/VideoFrameComponent.cpp
    Source/UI/FilmstripPanel.cpp
    Source/UI/FilmstripComponent.cpp
    Source/UI/CueReelLookAndFeel.cpp
    Source/UI/Icons.cpp
    Source/UI/IconButton.cpp
    Source/UI/Fonts.cpp
    Source/UI/TimeRulerComponent.cpp
    Source/UI/PlayheadOverlayComponent.cpp
    Source/UI/TransportOverlay.cpp
)

target_include_directories(CueReel PRIVATE Source)

target_compile_definitions(CueReel PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
)

target_link_libraries(CueReel PRIVATE
    ffmpeg_libs
    CueReelFonts
    juce::juce_audio_utils
    juce::juce_audio_processors
    juce::juce_dsp
    juce::juce_gui_extra
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)

cuereel_set_warnings(CueReel)

# The Standalone build swaps JUCE's stock StandaloneFilterApp for a custom JUCEApplication
# (native macOS title bar + the app's dark LookAndFeel, no floating "Options" button) - see
# Source/Standalone/StandaloneApp.cpp. Scoped to the Standalone target so the VST3/AU clients
# are untouched.
if(TARGET CueReel_Standalone)
    target_sources(CueReel_Standalone PRIVATE Source/Standalone/StandaloneApp.cpp)
    target_include_directories(CueReel_Standalone PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/Source)
    target_compile_definitions(CueReel_Standalone PRIVATE JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1)
endif()

enable_testing()
add_subdirectory(Tests)
