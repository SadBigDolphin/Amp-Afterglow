juce_add_plugin(Afterglow
    VERSION 0.1.0
    COMPANY_NAME "Melancholy Dolphin"
    BUNDLE_ID com.melancholydolphin.afterglow
    PLUGIN_MANUFACTURER_CODE Mdph
    PLUGIN_CODE AfGl
    PRODUCT_NAME "Amp-Afterglow"
    FORMATS VST3 Standalone
    VST3_CATEGORIES Fx Distortion
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data(AfterglowArt NAMESPACE AfterglowArt HEADER_NAME AfterglowArt.h
    SOURCES Assets/Afterglow.png)
target_link_libraries(Afterglow PRIVATE AfterglowArt)
target_sources(Afterglow PRIVATE Source/Processor.cpp Source/Editor.cpp)
target_compile_features(Afterglow PRIVATE cxx_std_20)
target_compile_definitions(Afterglow PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(Afterglow PRIVATE juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags)

option(AFTERGLOW_TESTS "Build offline checks and VST3 host" OFF)
if(AFTERGLOW_TESTS)
    add_executable(AfterglowChecks Tests/Checks.cpp)
    target_compile_features(AfterglowChecks PRIVATE cxx_std_20)
    target_link_libraries(AfterglowChecks PRIVATE Afterglow)
    target_include_directories(AfterglowChecks PRIVATE $<TARGET_PROPERTY:Afterglow,INCLUDE_DIRECTORIES>)
    target_compile_definitions(AfterglowChecks PRIVATE $<TARGET_PROPERTY:Afterglow,COMPILE_DEFINITIONS>)

    juce_add_console_app(AfterglowHost VERSION 0.1.0 PRODUCT_NAME AfterglowHost)
    target_sources(AfterglowHost PRIVATE Tests/Host.cpp)
    target_compile_features(AfterglowHost PRIVATE cxx_std_20)
    target_compile_definitions(AfterglowHost PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(AfterglowHost PRIVATE juce::juce_audio_processors juce::juce_recommended_config_flags)
endif()

if(MSVC)
    foreach(t Afterglow AfterglowChecks AfterglowHost)
        if(TARGET ${t})
            target_compile_options(${t} PRIVATE /MP5 /utf-8)
        endif()
    endforeach()
endif()
