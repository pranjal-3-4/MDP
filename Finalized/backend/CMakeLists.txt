cmake_minimum_required(VERSION 3.16)
project(voltiq-backend VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(VOLTIQ_BUILD_TESTS "Build unit and integration tests" ON)
option(VOLTIQ_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)

find_package(Threads REQUIRED)
# Boost.Asio and Boost.Beast are header-only, so no compiled components needed.
find_package(Boost 1.74 REQUIRED)

set(VOLTIQ_WARNINGS -Wall -Wextra -Wpedantic -Wshadow)
if(VOLTIQ_WARNINGS_AS_ERRORS)
  list(APPEND VOLTIQ_WARNINGS -Werror)
endif()

# --- core: measurement model, protocol, energy math, simulated source -------
add_library(voltiq_core STATIC
  src/measurement.cpp
  src/protocol.cpp
  src/simulation_model.cpp
  src/simulated_source.cpp
  src/device_frame.cpp
  src/bridge_ingest_source.cpp
)
target_include_directories(voltiq_core PUBLIC include)
target_link_libraries(voltiq_core PUBLIC Threads::Threads)
target_compile_options(voltiq_core PRIVATE ${VOLTIQ_WARNINGS})

# --- net: WebSocket server (Boost.Beast) -------------------------------------
add_library(voltiq_net STATIC src/ws_server.cpp)
target_link_libraries(voltiq_net PUBLIC voltiq_core Boost::headers)
target_compile_options(voltiq_net PRIVATE ${VOLTIQ_WARNINGS})

# --- executable --------------------------------------------------------------
add_executable(voltiq-backend src/main.cpp)
target_link_libraries(voltiq-backend PRIVATE voltiq_net)
target_compile_options(voltiq-backend PRIVATE ${VOLTIQ_WARNINGS})

# Host-side relay: Wokwi serial (RFC2217 / stdin) -> backend ingest port.
# Plain POSIX sockets, so it needs nothing beyond voltiq_core.
add_executable(voltiq-bridge src/bridge_main.cpp)
target_link_libraries(voltiq-bridge PRIVATE voltiq_core)
target_compile_options(voltiq-bridge PRIVATE ${VOLTIQ_WARNINGS})

install(TARGETS voltiq-backend voltiq-bridge RUNTIME DESTINATION bin)

# --- tests -------------------------------------------------------------------
if(VOLTIQ_BUILD_TESTS)
  enable_testing()

  add_executable(voltiq_tests tests/test_core.cpp)
  target_link_libraries(voltiq_tests PRIVATE voltiq_core)
  target_compile_options(voltiq_tests PRIVATE ${VOLTIQ_WARNINGS})
  add_test(NAME core COMMAND voltiq_tests)
  set_tests_properties(core PROPERTIES TIMEOUT 30)

  add_executable(voltiq_bridge_tests tests/test_bridge.cpp)
  target_link_libraries(voltiq_bridge_tests PRIVATE voltiq_core)
  target_compile_options(voltiq_bridge_tests PRIVATE ${VOLTIQ_WARNINGS})
  add_test(NAME bridge COMMAND voltiq_bridge_tests)
  set_tests_properties(bridge PROPERTIES TIMEOUT 60)

  add_executable(voltiq_ws_tests tests/test_ws_server.cpp)
  target_link_libraries(voltiq_ws_tests PRIVATE voltiq_net)
  target_compile_options(voltiq_ws_tests PRIVATE ${VOLTIQ_WARNINGS})
  add_test(NAME ws_server COMMAND voltiq_ws_tests)
  set_tests_properties(ws_server PROPERTIES TIMEOUT 30)
endif()
