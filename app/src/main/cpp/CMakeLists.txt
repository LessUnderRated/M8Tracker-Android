cmake_minimum_required(VERSION 3.22)
project(ax8 CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
file(GLOB CORE CONFIGURE_DEPENDS core/*.cpp)
add_library(ax8 SHARED android/shell.cpp ${CORE}
  third_party/braids/analog_oscillator.cc third_party/braids/digital_oscillator.cc third_party/braids/macro_oscillator.cc
  third_party/braids/resources.cc third_party/stmlib/utils/random.cc third_party/plaits/plaits_waves.cpp)
target_include_directories(ax8 PRIVATE core third_party)
# TEST disables the Cortex-M specific memory sections in the Mutable sources
target_compile_definitions(ax8 PRIVATE TEST)
target_compile_options(ax8 PRIVATE -O3 -ffp-contract=fast -fno-math-errno -Wno-deprecated-declarations)
target_link_options(ax8 PRIVATE -Wl,-z,max-page-size=16384)
target_link_libraries(ax8 aaudio amidi GLESv3 log android)
