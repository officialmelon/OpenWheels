cmake_minimum_required(VERSION 3.25)

# This is deliberately a standalone xsdk target. The desktop/iOS/Android
# Cocos2d-x build in the repository root is not an Xbox build and must not
# inherit this PowerPC toolchain.
project(OpenWheelsXboxProbe CXX)

if(NOT XSDK)
    message(FATAL_ERROR
        "Configure this project with xsdk/cmake/xsdk.cmake; see docs/XBOX360.md")
endif()

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(OpenWheelsXboxProbe
    main.cpp
)

target_compile_options(OpenWheelsXboxProbe PRIVATE
    -Wall
    -Wextra
    -Werror
)

# A distinct title ID keeps this diagnostic executable's save namespace
# separate from any future OpenWheels game title.
xsdk_add_xex(OpenWheelsXboxProbe
    TITLE_ID 0x4F575850
    NAME "OpenWheels Xbox Probe"
    VERSION 0.1.0.0
)
