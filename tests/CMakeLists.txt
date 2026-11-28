add_executable(DubgefahrenTests
    TestHelpers.h
    test_DspMath.cpp
    test_SlotFields.cpp
    test_Oscillator.cpp
    test_Lfo.cpp
    test_Envelope.cpp
    test_SirenVoice.cpp
    test_SamplePlayer.cpp
    test_SampleRegion.cpp
    test_GrainStretch.cpp
    test_PadRouter.cpp
    test_NoteMap.cpp
    test_PadQuantize.cpp
    test_DelayedEventQueue.cpp
    test_FxUnits.cpp
    test_Saturator.cpp
    test_Phaser.cpp
    test_Macros.cpp
    test_TapeDelay.cpp
    test_SpringReverb.cpp
    test_FxChain.cpp
    test_Kit.cpp
    test_Engine.cpp)
target_link_libraries(DubgefahrenTests PRIVATE dg_engine Catch2::Catch2WithMain)
include(Catch)
catch_discover_tests(DubgefahrenTests)

juce_add_console_app(DubgefahrenPluginTests PRODUCT_NAME "DubgefahrenPluginTests")
target_sources(DubgefahrenPluginTests PRIVATE plugin/test_PluginProcessor.cpp plugin/test_KitFile.cpp plugin/test_Config.cpp plugin/test_Editor.cpp plugin/test_CpuMeter.cpp plugin/test_SampleFiles.cpp plugin/test_SampleLoader.cpp plugin/test_Samples.cpp plugin/test_Look.cpp plugin/test_PadGlow.cpp plugin/test_Waveform.cpp plugin/test_PadMapping.cpp plugin/test_PadProfile.cpp plugin/test_UserSettings.cpp plugin/test_SettingsDialog.cpp plugin/test_PadColours.cpp plugin/test_Controls.cpp)
target_link_libraries(DubgefahrenPluginTests PRIVATE dg_plugin_shared Catch2::Catch2WithMain)
# Tests lesen und schreiben nie die Einstellungsdatei des Entwicklers.
target_compile_definitions(DubgefahrenPluginTests PRIVATE DG_NO_USER_SETTINGS=1)
catch_discover_tests(DubgefahrenPluginTests)

add_test(NAME install_keeps_existing_config
    COMMAND ${CMAKE_COMMAND}
        -DSCRIPT=${PROJECT_SOURCE_DIR}/cmake/InstallBundle.cmake
        -DWORK=${CMAKE_CURRENT_BINARY_DIR}/install_test
        -P ${CMAKE_CURRENT_SOURCE_DIR}/InstallBundleTest.cmake)
