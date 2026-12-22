cmake_minimum_required(VERSION 3.22)
project(Septima VERSION 0.9.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()
find_package(Threads REQUIRED)

add_library(reverb_dsp STATIC src/dsp/EarlyField.cpp src/dsp/EchoFeed.cpp src/dsp/GateField.cpp src/dsp/M7Reverb.cpp src/dsp/LateEngine.cpp src/dsp/LawTable.cpp src/dsp/M7Laws.cpp src/dsp/OctaveFilter.cpp src/dsp/MasterEq.cpp)
target_include_directories(reverb_dsp PUBLIC src/dsp)
target_compile_options(reverb_dsp PRIVATE -O3 -mavx2 -mfma -ffp-contract=fast -Wall -Wextra)

add_executable(analyse tools/analyse.cpp)
target_link_libraries(analyse PRIVATE reverb_dsp Threads::Threads)
find_package(Threads REQUIRED)
add_executable(enginetest tools/enginetest.cpp)
target_link_libraries(enginetest PRIVATE reverb_dsp Threads::Threads)

# Plugin

option(SEPTIMA_BUILD_PLUGIN "Build the plugin" OFF)
set(SEPTIMA_JUCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/libs/JUCE" CACHE PATH "JUCE 8 source folder")
set(SEPTIMA_CLAP_DIR "${CMAKE_CURRENT_SOURCE_DIR}/libs/clap-juce-extensions" CACHE PATH "clap-juce-extensions source folder")
if(SEPTIMA_BUILD_PLUGIN)
    add_subdirectory("${SEPTIMA_JUCE_DIR}" "${CMAKE_BINARY_DIR}/JUCE" EXCLUDE_FROM_ALL)
    juce_add_binary_data(SeptimaFonts NAMESPACE FontData HEADER_NAME FontData.h SOURCES assets/fonts/Outfit-Light.ttf assets/fonts/Outfit-Regular.ttf assets/fonts/Outfit-Medium.ttf)
    juce_add_binary_data(SeptimaBank NAMESPACE BankData HEADER_NAME BankData.h SOURCES presets/factory.tsv)
    juce_add_plugin(Septima
        PRODUCT_NAME "Septima"
        COMPANY_NAME "chmaha"
        BUNDLE_ID com.github.chmaha.septima
        PLUGIN_MANUFACTURER_CODE Chmh
        PLUGIN_CODE Sptm
        FORMATS VST3
        VST3_CATEGORIES Fx Reverb
        COPY_PLUGIN_AFTER_BUILD OFF)
    target_sources(Septima PRIVATE src/plugin/Processor.cpp src/plugin/Surround.cpp src/plugin/Parameters.cpp src/plugin/Presets.cpp src/plugin/Editor.cpp src/gui/Knob.cpp src/gui/Skin.cpp)
    target_include_directories(Septima PUBLIC src/plugin src/gui)
    target_compile_definitions(Septima PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
    target_link_libraries(Septima PRIVATE reverb_dsp SeptimaFonts SeptimaBank juce::juce_audio_processors PUBLIC juce::juce_recommended_config_flags)
    file(READ "${SEPTIMA_CLAP_DIR}/src/wrapper/clap-juce-wrapper.cpp" SEPTIMA_CLAP_WRAPPER)
    if(NOT SEPTIMA_CLAP_WRAPPER MATCHES "clap_juce_surround")
        find_package(Git REQUIRED)
        execute_process(COMMAND "${GIT_EXECUTABLE}" apply --ignore-whitespace "${CMAKE_CURRENT_SOURCE_DIR}/patches/clap-juce-extensions-surround.patch" WORKING_DIRECTORY "${SEPTIMA_CLAP_DIR}" COMMAND_ERROR_IS_FATAL ANY)
    endif()
    add_subdirectory("${SEPTIMA_CLAP_DIR}" "${CMAKE_BINARY_DIR}/clap-juce-extensions" EXCLUDE_FROM_ALL)
    clap_juce_extensions_plugin(TARGET Septima CLAP_ID com.github.chmaha.septima CLAP_FEATURES audio-effect reverb stereo)

    juce_add_console_app(SeptimaTest PRODUCT_NAME "SeptimaTest")
    target_sources(SeptimaTest PRIVATE tools/plugintest.cpp)
    target_link_libraries(SeptimaTest PRIVATE Septima reverb_dsp)
    target_include_directories(SeptimaTest PRIVATE src/plugin src/gui $<TARGET_PROPERTY:Septima,INCLUDE_DIRECTORIES>)
    target_compile_definitions(SeptimaTest PRIVATE $<FILTER:$<TARGET_PROPERTY:Septima,COMPILE_DEFINITIONS>,EXCLUDE,JUCE_STANDALONE_APPLICATION>)

    juce_add_console_app(SeptimaHostCheck PRODUCT_NAME "SeptimaHostCheck")
    target_sources(SeptimaHostCheck PRIVATE tools/hostcheck.cpp)
    target_compile_definitions(SeptimaHostCheck PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(SeptimaHostCheck PRIVATE juce::juce_audio_processors juce::juce_recommended_config_flags)
    juce_add_console_app(HostLevels PRODUCT_NAME "HostLevels")
    target_sources(HostLevels PRIVATE tools/hostlevels.cpp)
    target_compile_definitions(HostLevels PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(HostLevels PRIVATE juce::juce_audio_processors juce::juce_recommended_config_flags)
    add_executable(clapcheck tools/clapcheck.cpp)
    target_link_libraries(clapcheck PRIVATE clap ${CMAKE_DL_LIBS})
endif()
