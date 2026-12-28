cmake_minimum_required(VERSION 3.22)

project(BESSEL VERSION 0.1.0)

# JUCE: di solito in third_party/JUCE (qui è un collegamento a quello di Aether)
set(BESSEL_JUCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/JUCE" CACHE PATH "Dove sta JUCE")
add_subdirectory("${BESSEL_JUCE_DIR}" JUCE)

# BESSEL: il synth FM a otto operatori, plugin VST3 / LV2 per Sol DAW (o un'altra DAW), e la stessa cosa come app a sé
# (Standalone) per provarlo con una tastiera MIDI. Il motore FM è C++ puro, senza JUCE
juce_add_plugin(Bessel
    PRODUCT_NAME "BESSEL"
    COMPANY_NAME "Neon"
    BUNDLE_ID "io.github.neonmusic.bessel"
    PLUGIN_MANUFACTURER_CODE Neon
    PLUGIN_CODE Bssl
    FORMATS Standalone VST3 LV2
    LV2URI "https://neonmusic.github.io/bessel"
    LV2_PLUGIN_CLASS "InstrumentPlugin"
    VST3_CATEGORIES Instrument Synth
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE)

# Il motore FM, senza finestra: lo usano il plugin e i test
set(BESSEL_CORE_SOURCES
    src/engine/Algorithms.cpp
    src/engine/FmEngine.cpp
    src/engine/FmMorph.cpp
    src/engine/SyxBank.cpp
    src/engine/FmGenerate.cpp
    src/engine/FmEffects.cpp
    src/engine/FmGravity.cpp)

# Il plugin: manopole, processore, suoni di fabbrica e la finestra
set(BESSEL_PLUGIN_SOURCES
    src/plugin/BesselParams.cpp
    src/plugin/BesselProcessor.cpp
    src/plugin/FactorySounds.cpp
    src/plugin/BesselLibrary.cpp
    src/plugin/BesselEditor.cpp
    src/ui/BesselLook.cpp
    src/ui/OperatorRow.cpp
    src/ui/RoutingPanel.cpp
    src/ui/EnvelopePanel.cpp
    src/ui/SimplePage.cpp
    src/ui/LibraryPage.cpp
    src/ui/FxPage.cpp
    src/ui/GravityPage.cpp
    src/ui/LabPage.cpp)

target_sources(Bessel
    PRIVATE
        ${BESSEL_CORE_SOURCES}
        ${BESSEL_PLUGIN_SOURCES})

target_compile_definitions(Bessel
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(Bessel
    PRIVATE
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Test senza finestra: tabelle, inviluppi, algoritmi, motore, plugin. I suoni da ascoltare finiscono in test-wav/
juce_add_console_app(BesselTests
    PRODUCT_NAME "BesselTests")

target_sources(BesselTests
    PRIVATE
        ${BESSEL_CORE_SOURCES}
        ${BESSEL_PLUGIN_SOURCES}
        tests/TestMain.cpp
        tests/EngineTests.cpp
        tests/PluginTests.cpp)

target_compile_definitions(BesselTests
    PRIVATE
        BESSEL_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0)

target_link_libraries(BesselTests
    PRIVATE
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

if(MSVC)
    target_link_options(BesselTests PRIVATE /STACK:8388608)
endif()

# Prova del plugin come lo vede una DAW (lo carica dal file, suona, salva e ricarica lo stato)
juce_add_console_app(HostCheck
    PRODUCT_NAME "HostCheck")

target_sources(HostCheck
    PRIVATE
        tools/HostCheck.cpp)

target_compile_definitions(HostCheck
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_PLUGINHOST_VST3=1
        JUCE_PLUGINHOST_LV2=1)

target_link_libraries(HostCheck
    PRIVATE
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

# La finestra del plugin disegnata in un'immagine (per guardarla senza DAW)
juce_add_console_app(EditorSnapshot
    PRODUCT_NAME "EditorSnapshot")

target_sources(EditorSnapshot
    PRIVATE
        ${BESSEL_CORE_SOURCES}
        ${BESSEL_PLUGIN_SOURCES}
        tools/EditorSnapshot.cpp)

target_compile_definitions(EditorSnapshot
    PRIVATE
        JUCE_MODAL_LOOPS_PERMITTED=1
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0)

target_link_libraries(EditorSnapshot
    PRIVATE
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

# Sceglie e congela i suoni di fabbrica fatti con GENERATE: scrive src/plugin/FactoryGenerated.inc
juce_add_console_app(FreezeSounds
    PRODUCT_NAME "FreezeSounds")

target_sources(FreezeSounds
    PRIVATE
        ${BESSEL_CORE_SOURCES}
        ${BESSEL_PLUGIN_SOURCES}
        tools/FreezeSounds.cpp)

target_compile_definitions(FreezeSounds
    PRIVATE
        BESSEL_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0)

target_link_libraries(FreezeSounds
    PRIVATE
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
