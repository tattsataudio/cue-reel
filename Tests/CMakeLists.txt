# Pure-logic unit tests only (ClipTimeline time-mapping, trim edge cases). No FFmpeg/decode
# dependency, so this builds fast and needs no media files or real-time audio harness.
# See CLAUDE.md "Testing approach" for why VideoEngine/threading changes are verified
# manually instead.

juce_add_console_app(CueReel_Tests PRODUCT_NAME "Cue Reel Tests")

target_sources(CueReel_Tests PRIVATE
    TestRunner.cpp
    ClipTimelineTests.cpp
    FilmstripLayoutTests.cpp
    ${CMAKE_SOURCE_DIR}/Source/EditModel/ClipTimeline.cpp
)

target_include_directories(CueReel_Tests PRIVATE ${CMAKE_SOURCE_DIR}/Source)

target_link_libraries(CueReel_Tests PRIVATE
    juce::juce_core
    juce::juce_data_structures
    juce::juce_events
    juce::juce_graphics
)

target_compile_definitions(CueReel_Tests PRIVATE JUCE_STANDALONE_APPLICATION=1)
