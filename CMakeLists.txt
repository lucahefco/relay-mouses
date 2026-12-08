cmake_minimum_required(VERSION 3.16)
project(teensy_hid_proxy_core LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(PROXY_CORE_DIR firmware/TeensyHidProxy/src/proxy)
set(TEENSY_ADAPTER_DIR firmware/TeensyHidProxy/src/teensy)
set(PROXY_CORE_SOURCES
    ${PROXY_CORE_DIR}/auto_recoil_engine.cpp
    ${PROXY_CORE_DIR}/chunk_distributor.cpp
    ${PROXY_CORE_DIR}/dmr_recoil_engine.cpp
    ${PROXY_CORE_DIR}/hid_mouse_normalizer.cpp
    ${PROXY_CORE_DIR}/horizontal_fluidity.cpp
    ${PROXY_CORE_DIR}/mmb_controller.cpp
    ${PROXY_CORE_DIR}/mouse_accumulator.cpp
    ${PROXY_CORE_DIR}/movement_engine.cpp
    ${PROXY_CORE_DIR}/output_scheduler.cpp
    ${PROXY_CORE_DIR}/physical_motion_override.cpp
    ${PROXY_CORE_DIR}/profile_database.cpp
    ${PROXY_CORE_DIR}/profile_state.cpp
    ${PROXY_CORE_DIR}/random_stream.cpp
    ${PROXY_CORE_DIR}/visual_assist_fusion.cpp)
list(APPEND PROXY_CORE_SOURCES
    ${PROXY_CORE_DIR}/vision_lmb_engine.cpp
    ${PROXY_CORE_DIR}/visual_assist_receiver.cpp
    ${TEENSY_ADAPTER_DIR}/uart_receiver.cpp)

add_library(proxy_core STATIC ${PROXY_CORE_SOURCES})
target_include_directories(proxy_core PUBLIC
    ${PROXY_CORE_DIR}
    ${TEENSY_ADAPTER_DIR})
if(MSVC)
  target_compile_options(proxy_core PRIVATE /W4 /permissive-)
else()
  target_compile_options(proxy_core PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()

add_executable(proxy_tests tests/test_firmware.cpp)
target_link_libraries(proxy_tests PRIVATE proxy_core)
if(MSVC)
  target_compile_options(proxy_tests PRIVATE /W4 /permissive-)
else()
  target_compile_options(proxy_tests PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()

add_executable(shared_controller_tests tests/test_shared_controller.cpp)
target_link_libraries(shared_controller_tests PRIVATE proxy_core)
if(MSVC)
  target_compile_options(shared_controller_tests PRIVATE /W4 /permissive-)
else()
  target_compile_options(shared_controller_tests PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()

add_executable(packet_decode_cli tests/packet_decode_cli.cpp)
target_link_libraries(packet_decode_cli PRIVATE proxy_core)

enable_testing()
add_test(NAME proxy_tests COMMAND proxy_tests)
add_test(NAME shared_controller_tests COMMAND shared_controller_tests)
add_test(NAME firmware_no_blocking_delay
         COMMAND ${CMAKE_COMMAND}
                 -DROOT=${CMAKE_SOURCE_DIR}/firmware/TeensyHidProxy
                 -P ${CMAKE_SOURCE_DIR}/tests/check_no_blocking_delay.cmake)

option(BUILD_LAPTOP_VISION "Build the legacy C++ laptop prototype when present" OFF)
if(BUILD_LAPTOP_VISION AND EXISTS "${CMAKE_SOURCE_DIR}/laptop/CMakeLists.txt")
  add_subdirectory(laptop)
endif()

add_executable(dmr_repeat_tests tests/dmr_repeat_tests.cpp)
target_link_libraries(dmr_repeat_tests PRIVATE proxy_core)
add_test(NAME dmr_repeat_tests COMMAND dmr_repeat_tests)
