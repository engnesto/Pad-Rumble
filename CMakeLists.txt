cmake_minimum_required(VERSION 3.20)
project(PadRumble CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
add_compile_options(/W4)

add_library(PadRumble MODULE src/plugin.cpp)
target_compile_definitions(PadRumble PRIVATE IBM=1 APL=0 LIN=0 XPLM200 XPLM210 XPLM300 XPLM301 XPLM400)
target_include_directories(PadRumble PRIVATE sdk/CHeaders/XPLM sdk/CHeaders/Widgets)
target_link_libraries(PadRumble PRIVATE ${CMAKE_SOURCE_DIR}/sdk/Libraries/Win/XPLM_64.lib
    ${CMAKE_SOURCE_DIR}/sdk/Libraries/Win/XPWidgets_64.lib xinput)
set_target_properties(PadRumble PROPERTIES SUFFIX ".xpl"
    LIBRARY_OUTPUT_DIRECTORY "$<1:${CMAKE_SOURCE_DIR}/dist/PadRumble/win_x64>")

add_executable(test_effects tests/test_effects.cpp)
target_include_directories(test_effects PRIVATE src)
# Drives the real controller, so it is run by hand and not by ctest.
add_executable(pad_check tests/pad_check.cpp)
target_include_directories(pad_check PRIVATE src)
target_link_libraries(pad_check PRIVATE xinput)

enable_testing()
add_test(NAME effects COMMAND test_effects)
