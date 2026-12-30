cmake_minimum_required(VERSION 3.22)
project(VocalForge VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)

# ---- JUCE ----
FetchContent_Declare(
  JUCE
  GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
  GIT_TAG 8.0.4
  GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(JUCE)

# ---- Signalsmith Stretch (MIT-licensed phase-vocoder pitch shifter) ----
# Tag 1.1.0 is a single-header release (no CMake target), so we just fetch it
# and add its folder to the include path.
FetchContent_Declare(
  signalsmith_stretch
  GIT_REPOSITORY https://github.com/Signalsmith-Audio/signalsmith-stretch.git
  GIT_TAG 1.1.0
  GIT_SHALLOW TRUE
)
FetchContent_GetProperties(signalsmith_stretch)
if(NOT signalsmith_stretch_POPULATED)
  FetchContent_Populate(signalsmith_stretch)
endif()
set(SIGNALSMITH_INCLUDE_DIR "${signalsmith_stretch_SOURCE_DIR}")

# ---- Plugin target ----
juce_add_plugin(VocalForge
  COMPANY_NAME "VocalForge Audio"
  BUNDLE_ID "com.vocalforge.audio"
  IS_SYNTH FALSE
  NEEDS_MIDI_INPUT FALSE
  NEEDS_MIDI_OUTPUT FALSE
  IS_MIDI_EFFECT FALSE
  EDITOR_WANTS_KEYBOARD_FOCUS FALSE
  COPY_PLUGIN_AFTER_BUILD FALSE
  PLUGIN_MANUFACTURER_CODE Diy1
  PLUGIN_CODE Vfge
  FORMATS VST3
  PRODUCT_NAME "VocalForge"
)

target_sources(VocalForge PRIVATE
  Source/PluginProcessor.cpp
  Source/PluginEditor.cpp
)

target_compile_definitions(VocalForge PUBLIC
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0
  JUCE_VST3_CAN_REPLACE_VST2=0
)

target_include_directories(VocalForge PRIVATE "${SIGNALSMITH_INCLUDE_DIR}")

target_compile_options(VocalForge PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/wd4244 /wd4267 /wd4305>)

target_link_libraries(VocalForge PRIVATE
  juce::juce_audio_utils
  juce::juce_dsp
  PUBLIC
  juce::juce_recommended_config_flags
  juce::juce_recommended_lto_flags
  juce::juce_recommended_warning_flags
)