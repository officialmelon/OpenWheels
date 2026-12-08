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

# Compile the exact modified Box2D source used by OpenWheels. The root build
# normally adds this library after cocos2d-x and replaces its ext_box2d
# dependency; the isolated Xbox probe needs only the static library itself.
set(OW_BOX2D_ROOT "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/box2d")
file(GLOB_RECURSE OW_BOX2D_SOURCES CONFIGURE_DEPENDS
    "${OW_BOX2D_ROOT}/Box2D/*.cpp"
)
if(NOT OW_BOX2D_SOURCES)
    message(FATAL_ERROR "OpenWheels Box2D sources not found in ${OW_BOX2D_ROOT}")
endif()

add_library(OpenWheelsBox2D STATIC ${OW_BOX2D_SOURCES})
target_include_directories(OpenWheelsBox2D PUBLIC "${OW_BOX2D_ROOT}")
target_compile_options(OpenWheelsBox2D PRIVATE
    -ffp-contract=off
    -fno-fast-math
)

# Compile the controller provider against the same input abstraction used by the game.
# It is an object-only target until the Cocos/XSDK platform runtime is brought together.
add_library(OpenWheelsXboxPlatformAdapters OBJECT
    "${CMAKE_CURRENT_LIST_DIR}/../src/input/Gamepad.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/platform/xbox360/XboxGamepad.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/platform/xbox360/XboxGLView.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/platform/xbox360/XboxCocosRendererBridge.cpp"
)
target_include_directories(OpenWheelsXboxPlatformAdapters PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}/../src"
    "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/cocos2d-x"
    "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/cocos2d-x/cocos"
    "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/cocos2d-x/cocos/platform"
    "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/cocos2d-x/cocos/platform/linux"
    "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/cocos2d-x/cocos/base"
    "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/cocos2d-x/external"
)
target_compile_definitions(OpenWheelsXboxPlatformAdapters PRIVATE
    LINUX=1
    OW_XBOX360=1
    OW_PLATFORM_XBOX360=1
)
target_compile_options(OpenWheelsXboxPlatformAdapters PRIVATE
    -Wall
    -Wextra
    -Werror
    -ffp-contract=off
    -fno-fast-math
)

# Keep the XAM save adapter separate from the gamepad core: the probe links
# storage for its mount/flush smoke check, while gameplay input remains an
# object-only compile check until the Cocos application is linked.
add_library(OpenWheelsXboxStorage OBJECT
    "${CMAKE_CURRENT_LIST_DIR}/../src/platform/xbox360/XboxSaveStore.cpp"
)
target_include_directories(OpenWheelsXboxStorage PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}/../src"
)
target_compile_options(OpenWheelsXboxStorage PRIVATE
    -Wall
    -Wextra
    -Werror
    -ffp-contract=off
    -fno-fast-math
)

# Compile the patched Cocos command renderer and Texture2D implementation as
# object files. The actual Xenos application/device layer and full Cocos link
# are separate follow-up work; this target catches API/layout drift immediately.
set(OW_COCOS_ROOT "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/cocos2d-x")
if(EXISTS "${OW_COCOS_ROOT}/cocos/renderer/CCRenderer.cpp")
    add_library(OpenWheelsXboxCocosRenderer OBJECT
        "${OW_COCOS_ROOT}/cocos/renderer/CCRenderer.cpp"
        "${OW_COCOS_ROOT}/cocos/renderer/CCTexture2D.cpp"
        "${OW_COCOS_ROOT}/cocos/platform/CCGLView.cpp"
        "${OW_COCOS_ROOT}/cocos/base/CCDirector.cpp"
    )
    target_include_directories(OpenWheelsXboxCocosRenderer PRIVATE
        "${CMAKE_CURRENT_LIST_DIR}/../src"
        "${OW_COCOS_ROOT}"
        "${OW_COCOS_ROOT}/cocos"
        "${OW_COCOS_ROOT}/cocos/platform"
        "${OW_COCOS_ROOT}/cocos/platform/linux"
        "${OW_COCOS_ROOT}/cocos/base"
        "${OW_COCOS_ROOT}/cocos/audio/include"
        "${OW_COCOS_ROOT}/extensions"
        "${OW_COCOS_ROOT}/external"
    )
    target_compile_definitions(OpenWheelsXboxCocosRenderer PRIVATE
        LINUX=1
        OW_XBOX360=1
    )
    target_compile_options(OpenWheelsXboxCocosRenderer PRIVATE
        -ffp-contract=off
        -fno-fast-math
        -Wno-deprecated-declarations
    )
endif()


# Compile the application entry, Cocos view, custom DrawNode and Xbox storage
# adapter against the same 3.17.2 headers. This is still an object-level
# integration target until the remaining Cocos subsystems and audio backend
# are ported and linked together.
file(GLOB OW_XBOX_GAME_INCLUDE_DIRS LIST_DIRECTORIES true
    "${CMAKE_CURRENT_LIST_DIR}/../src/game/*"
    "${CMAKE_CURRENT_LIST_DIR}/../src/editor/*"
)
list(FILTER OW_XBOX_GAME_INCLUDE_DIRS INCLUDE REGEX "/src/(game|editor)/[^/]+$")
add_library(OpenWheelsXboxGameCore OBJECT
    "${CMAKE_CURRENT_LIST_DIR}/../src/platform/xbox360/XboxMain.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/game/app/AppDelegate.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/platform/xbox360/XboxFileUtils.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/game/render/FFDrawNode.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/qol/BloodCompositor.cpp"
)
target_include_directories(OpenWheelsXboxGameCore PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}/../src"
    "${CMAKE_CURRENT_LIST_DIR}/../src/net"
    "${CMAKE_CURRENT_LIST_DIR}/../src/platform/stubs"
    "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/cocos2d-x"
    "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/cocos2d-x/cocos"
    "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/cocos2d-x/cocos/platform"
    "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/cocos2d-x/cocos/platform/linux"
    "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/cocos2d-x/cocos/base"
    "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/cocos2d-x/cocos/audio/include"
    "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/cocos2d-x/extensions"
    "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/cocos2d-x/external"
    ${OW_XBOX_GAME_INCLUDE_DIRS}
)
target_compile_definitions(OpenWheelsXboxGameCore PRIVATE
    LINUX=1
    OW_XBOX360=1
    OW_PLATFORM_XBOX360=1
)
target_compile_options(OpenWheelsXboxGameCore PRIVATE
    -ffp-contract=off
    -fno-fast-math
    -Wno-deprecated-declarations
)

# Compile the XSDK-backed GLView and FileUtils delegate against the pinned
# Cocos platform headers. This catches platform-service API drift separately
# from the renderer command path above.
add_library(OpenWheelsXboxCocosPlatform OBJECT
    "${CMAKE_CURRENT_LIST_DIR}/../src/platform/xbox360/XboxGLView.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/platform/xbox360/XboxFileUtils.cpp"
)
target_include_directories(OpenWheelsXboxCocosPlatform PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}/../src"
    "${OW_COCOS_ROOT}"
    "${OW_COCOS_ROOT}/cocos"
    "${OW_COCOS_ROOT}/cocos/platform"
    "${OW_COCOS_ROOT}/cocos/platform/linux"
    "${OW_COCOS_ROOT}/cocos/base"
    "${OW_COCOS_ROOT}/cocos/audio/include"
    "${OW_COCOS_ROOT}/external"
)
target_compile_definitions(OpenWheelsXboxCocosPlatform PRIVATE
    LINUX=1
    OW_XBOX360=1
    OW_PLATFORM_XBOX360=1
)
target_compile_options(OpenWheelsXboxCocosPlatform PRIVATE
    -ffp-contract=off
    -fno-fast-math
    -Wno-deprecated-declarations
)

# The application delegate is the actual game's startup scene entry. Compile
# it independently until the full Cocos engine library is cross-built/linked.
file(GLOB OW_XBOX_GAME_DIRS LIST_DIRECTORIES true
    "${CMAKE_CURRENT_LIST_DIR}/../src/game/*"
    "${CMAKE_CURRENT_LIST_DIR}/../src/editor/*"
)
add_library(OpenWheelsXboxApp OBJECT
    "${CMAKE_CURRENT_LIST_DIR}/../src/game/app/AppDelegate.cpp"
)
target_include_directories(OpenWheelsXboxApp PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}/../src"
    "${CMAKE_CURRENT_LIST_DIR}/../src/platform/stubs"
    ${OW_XBOX_GAME_DIRS}
    "${OW_COCOS_ROOT}"
    "${OW_COCOS_ROOT}/cocos"
    "${OW_COCOS_ROOT}/cocos/platform"
    "${OW_COCOS_ROOT}/cocos/platform/linux"
    "${OW_COCOS_ROOT}/cocos/base"
    "${OW_COCOS_ROOT}/cocos/audio/include"
    "${OW_COCOS_ROOT}/extensions"
    "${OW_COCOS_ROOT}/external"
)
target_compile_definitions(OpenWheelsXboxApp PRIVATE
    LINUX=1
    OW_XBOX360=1
    OW_PLATFORM_XBOX360=1
)
target_compile_options(OpenWheelsXboxApp PRIVATE
    -ffp-contract=off
    -fno-fast-math
    -Wno-deprecated-declarations
)

# Compile the game entry point separately; it will be linked with Cocos and
# the full game source set once the remaining engine backends are available.
add_library(OpenWheelsXboxGameEntry OBJECT game_main.cpp)
target_include_directories(OpenWheelsXboxGameEntry PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}/../src"
    "${CMAKE_CURRENT_LIST_DIR}/../src/game/app"
    "${OW_COCOS_ROOT}"
    "${OW_COCOS_ROOT}/cocos"
    "${OW_COCOS_ROOT}/cocos/platform"
    "${OW_COCOS_ROOT}/cocos/platform/linux"
    "${OW_COCOS_ROOT}/cocos/base"
    "${OW_COCOS_ROOT}/cocos/audio/include"
    "${OW_COCOS_ROOT}/extensions"
    "${OW_COCOS_ROOT}/external"
)
target_compile_definitions(OpenWheelsXboxGameEntry PRIVATE
    LINUX=1
    OW_XBOX360=1
    OW_PLATFORM_XBOX360=1
)
target_compile_options(OpenWheelsXboxGameEntry PRIVATE
    -Wall
    -Wextra
    -Werror
    -ffp-contract=off
    -fno-fast-math
    -Wno-deprecated-declarations
)

# The Cocos FileUtils adapter is intentionally not compiled under Cocos' Linux
# platform macro: that macro pulls in the Linux OpenGL/GLEW header, which is not
# an Xbox platform implementation. Enable this only from a future Cocos/Xenos
# platform build after the engine's platform headers have been patched.
option(OW_XBOX_COMPILE_COCOS_FILEUTILS
    "Compile Xbox FileUtils when a patched Cocos/Xenos platform header is available" OFF)
if(OW_XBOX_COMPILE_COCOS_FILEUTILS)
    set(OW_COCOS_ROOT "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/cocos2d-x")
    if(NOT EXISTS "${OW_COCOS_ROOT}/cocos/platform/CCFileUtils.h")
        message(FATAL_ERROR "OW_XBOX_COMPILE_COCOS_FILEUTILS requires Cocos2d-x 3.17.2")
    endif()
    add_library(OpenWheelsXboxCocosFileUtils OBJECT
        "${CMAKE_CURRENT_LIST_DIR}/../src/platform/xbox360/XboxFileUtils.cpp"
    )
    target_include_directories(OpenWheelsXboxCocosFileUtils PRIVATE
        "${CMAKE_CURRENT_LIST_DIR}/cocos-shim"
        "${CMAKE_CURRENT_LIST_DIR}/../src"
        "${OW_COCOS_ROOT}/cocos"
        "${OW_COCOS_ROOT}/external"
    )
    target_compile_options(OpenWheelsXboxCocosFileUtils PRIVATE
        -ffp-contract=off
        -fno-fast-math
    )
endif()

add_executable(OpenWheelsXboxProbe
    main.cpp
    "${CMAKE_CURRENT_LIST_DIR}/../src/platform/xbox360/XboxRenderer.cpp"
)

target_compile_options(OpenWheelsXboxProbe PRIVATE
    -Wall
    -Wextra
    -Werror
)
target_include_directories(OpenWheelsXboxProbe PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}/../src"
)
target_sources(OpenWheelsXboxProbe PRIVATE
    $<TARGET_OBJECTS:OpenWheelsXboxStorage>
)
target_link_libraries(OpenWheelsXboxProbe PRIVATE OpenWheelsBox2D)

# A distinct title ID keeps this diagnostic executable's save namespace
# separate from any future OpenWheels game title.
# Compile the first Xenos-backed 2D primitive shaders used by the renderer bring-up.
xsdk_add_shaders(OpenWheelsXboxProbe
    ow_quad.vert
    ow_quad.frag
    ow_textured.vert
    ow_textured.frag
)

xsdk_add_xex(OpenWheelsXboxProbe
    TITLE_ID 0x4F575850
    NAME "OpenWheels Xbox Probe"
    VERSION 0.1.0.0
)
