cmake_minimum_required(VERSION 3.28)
project(pixelzero_infinity LANGUAGES C CXX)

set(PIXELZERO_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(PIXELZERO_BUILD_CLI OFF CACHE BOOL "" FORCE)
add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../.." "${CMAKE_CURRENT_BINARY_DIR}/pixelzero_sdk")

pixelzero_add_app(pixelzero_infinity
    SOURCES
        src/main.cpp
        src/net/infinity_proto.cpp
        src/net/transfer_engine.cpp
        src/state/infinity_store.cpp
        src/screens/onboarding_screen.cpp
        src/screens/receive_screen.cpp
        src/screens/send_screen.cpp
        src/screens/transfer_screen.cpp
        src/screens/group_screen.cpp
        src/screens/devices_screen.cpp
        src/screens/history_screen.cpp
        src/screens/settings_screen.cpp
)

target_include_directories(pixelzero_infinity PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
)
