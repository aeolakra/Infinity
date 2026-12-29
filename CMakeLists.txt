cmake_minimum_required(VERSION 3.28)
project(pixelzero_infinity LANGUAGES C CXX)

set(PIXELZERO_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(PIXELZERO_BUILD_CLI OFF CACHE BOOL "" FORCE)
set(PIXELZERO_SDK_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." CACHE PATH "Path to the Pixel0 SDK")
add_subdirectory("${PIXELZERO_SDK_ROOT}" "${CMAKE_CURRENT_BINARY_DIR}/pixelzero_sdk")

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

option(INFINITY_BUILD_TESTS "Build desktop transfer regression tests" OFF)
if(INFINITY_BUILD_TESTS AND NOT ANDROID AND NOT IOS)
    enable_testing()
    add_executable(test_receive test_receive.cpp src/net/infinity_proto.cpp)
    add_executable(test_transfer_engine test_transfer_engine.cpp
        src/net/infinity_proto.cpp src/net/transfer_engine.cpp)
    target_link_libraries(test_transfer_engine PRIVATE pixelzero::foundation)
    foreach(test_target IN ITEMS test_receive test_transfer_engine)
        target_include_directories(${test_target} PRIVATE src)
        target_compile_features(${test_target} PRIVATE cxx_std_23)
        target_compile_options(${test_target} PRIVATE -UNDEBUG)
        if(WIN32)
            target_link_libraries(${test_target} PRIVATE ws2_32)
        endif()
        add_test(NAME ${test_target} COMMAND ${test_target})
        set_tests_properties(${test_target} PROPERTIES TIMEOUT 30)
    endforeach()
endif()
