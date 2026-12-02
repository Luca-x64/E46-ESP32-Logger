cmake_minimum_required(VERSION 3.16)
project(E46HostTests LANGUAGES CXX)
enable_testing()

# One build/test entry point for every offline suite.
function(add_host_test target source)
  add_executable(${target} ${source})
  target_compile_features(${target} PRIVATE cxx_std_17)
  target_include_directories(${target} PRIVATE include lib/CarCore)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4)
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
  endif()
  add_test(NAME ${target} COMMAND ${target})
endfunction()

add_host_test(car_tests tests/core_tests.cpp)
add_host_test(ftdi_tests tests/ftdi_tests.cpp)
add_host_test(ftdi_host_tests tests/ftdi_host_tests.cpp)
target_include_directories(ftdi_host_tests PRIVATE tests/usb_mock)
add_host_test(ms42_ds2_tests tests/ms42_ds2_tests.cpp)
add_host_test(ms42_analog_tests tests/ms42_analog_tests.cpp)
add_host_test(ms42_monitor_tests tests/ms42_monitor_tests.cpp)
add_host_test(ms42_wifi_tests tests/ms42_wifi_tests.cpp)

find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_custom_target(display_config ALL
  COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/scripts/display_config.py
          --header ${CMAKE_CURRENT_SOURCE_DIR}/include/display_config_generated.h
  WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
add_host_test(display_ui_tests tests/display_ui_tests.cpp)
add_dependencies(display_ui_tests display_config)
add_host_test(ssd1309_tests tests/ssd1309_tests.cpp)
add_dependencies(ssd1309_tests display_config)
add_test(NAME dashboard_tests
  COMMAND ${Python3_EXECUTABLE} -m unittest discover
          -s ${CMAKE_CURRENT_SOURCE_DIR}/tests -p test_*.py -v)

add_executable(ms42_decode scripts/ms42_decode.cpp)
target_compile_features(ms42_decode PRIVATE cxx_std_17)
target_include_directories(ms42_decode PRIVATE include)
