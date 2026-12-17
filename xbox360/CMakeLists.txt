cmake_minimum_required(VERSION 3.25)

# This is deliberately a standalone xsdk target. The desktop/iOS/Android
# Cocos2d-x build in the repository root is not an Xbox build and must not
# inherit this PowerPC toolchain.
project(OpenWheelsXboxProbe C CXX)

if(NOT XSDK)
    message(FATAL_ERROR
        "Configure this project with xsdk/cmake/xsdk.cmake; see docs/XBOX360.md")
endif()

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)

# XSDK's SDL audio driver feeds the console output. FAudio supplies the
# XAudio2-compatible mixer used by the Cocos AudioEngine adapter.
set(OW_SDL_XENON_ROOT "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/SDL-xenon")
set(OW_FAUDIO_XENON_ROOT "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/FAudio-xenon")
if(EXISTS "${OW_SDL_XENON_ROOT}/CMakeLists.txt" AND
   EXISTS "${OW_FAUDIO_XENON_ROOT}/CMakeLists.txt")
    set(SDL_SHARED OFF CACHE BOOL "Build SDL3 statically" FORCE)
    set(SDL_STATIC ON CACHE BOOL "Build SDL3 statically" FORCE)
    set(SDL_INSTALL OFF CACHE BOOL "Do not install SDL3 in this build" FORCE)
    set(SDL_AUDIO ON CACHE BOOL "Enable SDL audio" FORCE)
    set(SDL_VIDEO OFF CACHE BOOL "Disable unused SDL video subsystem" FORCE)
    set(SDL_GPU OFF CACHE BOOL "Disable unused SDL GPU subsystem" FORCE)
    set(SDL_RENDER OFF CACHE BOOL "Disable unused SDL render subsystem" FORCE)
    set(SDL_JOYSTICK OFF CACHE BOOL "XAM owns controller input" FORCE)
    set(SDL_HAPTIC OFF CACHE BOOL "XAM owns controller vibration" FORCE)
    set(SDL_TESTS OFF CACHE BOOL "Disable SDL tests" FORCE)
    set(SDL_EXAMPLES OFF CACHE BOOL "Disable SDL examples" FORCE)
    add_subdirectory("${OW_SDL_XENON_ROOT}" "${CMAKE_BINARY_DIR}/SDL3")

    set(SDL3_INCLUDE_DIRS "${OW_SDL_XENON_ROOT}/include")
    set(SDL3_LIBRARIES SDL3-static)
    set(BUILD_SHARED_LIBS OFF CACHE BOOL "Build FAudio statically" FORCE)
    set(BUILD_SDL3 ON CACHE BOOL "Use SDL3 as the FAudio platform backend" FORCE)
    set(BUILD_TESTS OFF CACHE BOOL "Disable FAudio host tests" FORCE)
    set(BUILD_UTILS OFF CACHE BOOL "Disable FAudio utilities" FORCE)
    set(FAUDIO_INSTALL OFF CACHE BOOL "Do not install FAudio in this build" FORCE)
    set(XNASONG ON CACHE BOOL "Build Ogg Vorbis song decoder" FORCE)
    add_subdirectory("${OW_FAUDIO_XENON_ROOT}" "${CMAKE_BINARY_DIR}/FAudio")
else()
    message(FATAL_ERROR
        "SDL-xenon and FAudio-xenon checkouts are required; see the Xbox workflow")
endif()

# Build the pinned Cocos2d-x engine as a real XSDK static library. The Cocos
# checkout is patched by tools/patch_cocos_xbox360.py with a Generic/XSDK
# platform branch; it must not select the Linux desktop CMake backend.
set(OW_COCOS_ROOT "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/cocos2d-x")
if(NOT EXISTS "${OW_COCOS_ROOT}/CMakeLists.txt")
    message(FATAL_ERROR "Cocos2d-x checkout missing at ${OW_COCOS_ROOT}")
endif()
set(OW_XBOX360 ON)

# Keep Cocos class layout and feature gates identical in the engine, game,
# audio adapter and GLView/FileUtils objects. OpenWheels uses its own Box2D
# implementation; Cocos' built-in Chipmunk/3D/NavMesh physics is not used.
set(OW_COCOS_ABI_DEFINITIONS
    LINUX=1
    OW_XBOX360=1
    OW_PLATFORM_XBOX360=1
    CC_ENABLE_SCRIPT_BINDING=0
    CC_USE_TIFF=0
    CC_USE_WEBP=0
    CC_USE_PHYSICS=0
    CC_USE_3D_PHYSICS=0
    CC_USE_NAVMESH=0
    CC_ENABLE_BULLET_INTEGRATION=0
)

# Build all third-party dependencies with the PowerPC compiler. The upstream
# Cocos v3-deps bundle contains desktop/ARM archives only and is never linked
# into an XSDK image.
set(OW_XBOX360_DEPS_ROOT "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/xbox360-deps")
foreach(required_dep freetype zlib libpng libjpeg-turbo)
    if(NOT EXISTS "${OW_XBOX360_DEPS_ROOT}/${required_dep}/CMakeLists.txt")
        message(FATAL_ERROR
            "Missing Xbox source dependency '${required_dep}'. Run tools/fetch_engine.sh --xbox first.")
    endif()
endforeach()

# zlib (static only). Cocos unzip and libpng both use this target.
set(ZLIB_BUILD_EXAMPLES OFF CACHE BOOL "Disable zlib host tools" FORCE)
set(SKIP_INSTALL_ALL ON CACHE BOOL "Do not install target dependencies" FORCE)
add_subdirectory("${OW_XBOX360_DEPS_ROOT}/zlib" "${CMAKE_CURRENT_BINARY_DIR}/xbox-deps/zlib")
set_target_properties(zlib PROPERTIES EXCLUDE_FROM_ALL TRUE)
set_target_properties(zlibstatic PROPERTIES OUTPUT_NAME z)
if(NOT TARGET ZLIB::ZLIB)
    add_library(ZLIB::ZLIB ALIAS zlibstatic)
endif()
set(ZLIB_FOUND TRUE)
set(ZLIB_INCLUDE_DIR "${OW_XBOX360_DEPS_ROOT}/zlib")
set(ZLIB_INCLUDE_DIRS "${OW_XBOX360_DEPS_ROOT}/zlib;${CMAKE_CURRENT_BINARY_DIR}/xbox-deps/zlib")
set(ZLIB_LIBRARY zlibstatic)
set(ZLIB_LIBRARY_RELEASE zlibstatic)
set(ZLIB_LIBRARIES ZLIB::ZLIB)

# FreeType has no desktop Fontconfig/X11 dependency in the Xbox patch. Disable
# optional compressed-font backends so it remains self-contained.
set(FT_DISABLE_ZLIB ON CACHE BOOL "Disable FreeType zlib backend" FORCE)
set(FT_DISABLE_BZIP2 ON CACHE BOOL "Disable FreeType bzip2 backend" FORCE)
set(FT_DISABLE_PNG ON CACHE BOOL "Disable FreeType PNG backend" FORCE)
set(FT_DISABLE_HARFBUZZ ON CACHE BOOL "Disable FreeType HarfBuzz backend" FORCE)
set(FT_DISABLE_BROTLI ON CACHE BOOL "Disable FreeType Brotli backend" FORCE)
# CMake 4 removed compatibility policies older than 3.5. The pinned
# libjpeg-turbo 2.1.5.1 project still declares 2.8.12; request the supported
# 3.5 policy baseline for child projects without downgrading this toolchain.
set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
include(GNUInstallDirs)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "Build Xbox dependencies statically" FORCE)
add_subdirectory("${OW_XBOX360_DEPS_ROOT}/freetype" "${CMAKE_CURRENT_BINARY_DIR}/xbox-deps/freetype")

# PNG remains a supported game asset format and is built against the local
# zlib target; no host pkg-config or system library lookup is allowed.
# Tell libpng to use the explicit source + generated zlib include paths
# below instead of FindZLIB collapsing them to the source directory only.
set(PNG_BUILD_ZLIB ON CACHE BOOL "Use the XSDK-built zlib dependency" FORCE)
set(PNG_SHARED OFF CACHE BOOL "Do not build libpng shared library" FORCE)
set(PNG_STATIC ON CACHE BOOL "Build static libpng" FORCE)
set(PNG_TESTS OFF CACHE BOOL "Disable libpng tests" FORCE)
set(PNG_TOOLS OFF CACHE BOOL "Disable libpng host tools" FORCE)
set(PNG_EXECUTABLES OFF CACHE BOOL "Disable libpng host executables" FORCE)
set(PNG_HARDWARE_OPTIMIZATIONS OFF CACHE BOOL "Disable host CPU-specific PNG optimizations" FORCE)
add_subdirectory("${OW_XBOX360_DEPS_ROOT}/libpng" "${CMAKE_CURRENT_BINARY_DIR}/xbox-deps/libpng")

# libjpeg-turbo's portable scalar implementation builds on PowerPC; SIMD and
# host-only command-line tools are deliberately disabled.
set(ENABLE_SHARED OFF CACHE BOOL "Do not build libjpeg shared libraries" FORCE)
set(ENABLE_STATIC ON CACHE BOOL "Build libjpeg static library" FORCE)
set(WITH_SIMD OFF CACHE BOOL "Disable x86/ARM SIMD paths" FORCE)
set(WITH_TURBOJPEG OFF CACHE BOOL "Disable unused TurboJPEG wrapper" FORCE)
set(WITH_JAVA OFF CACHE BOOL "Disable Java wrapper" FORCE)
set(WITH_FUZZ OFF CACHE BOOL "Disable host fuzz tools" FORCE)
add_subdirectory("${OW_XBOX360_DEPS_ROOT}/libjpeg-turbo" "${CMAKE_CURRENT_BINARY_DIR}/xbox-deps/libjpeg-turbo")
foreach(host_tool cjpeg-static djpeg-static jpegtran-static rdjpgcom wrjpgcom)
    if(TARGET ${host_tool})
        set_target_properties(${host_tool} PROPERTIES EXCLUDE_FROM_ALL TRUE)
    endif()
endforeach()
# These source/build-tree headers are for jpeg-static's own compilation;
# Cocos receives its include directories separately below.
target_include_directories(jpeg-static PRIVATE
    "${OW_XBOX360_DEPS_ROOT}/libjpeg-turbo"
    "${CMAKE_CURRENT_BINARY_DIR}/xbox-deps/libjpeg-turbo"
)

# XSDK HTTP/HTTPS stack: Mbed TLS 3.6.7 plus the XSDK libcurl port.
# Use the same explicit target wiring as curl-xenon's own XSDK check title;
# this also keeps Mbed TLS' XSDK configuration attached to its libraries.
set(OW_MBEDTLS_XENON_ROOT "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/mbedtls-xenon")
set(OW_CURL_XENON_ROOT "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/curl-xenon")
foreach(required_network_dep "${OW_MBEDTLS_XENON_ROOT}/CMakeLists.txt" "${OW_CURL_XENON_ROOT}/CMakeLists.txt")
    if(NOT EXISTS "${required_network_dep}")
        message(FATAL_ERROR "Missing XSDK HTTP/TLS dependency: ${required_network_dep}")
    endif()
endforeach()
set(ENABLE_TESTING OFF CACHE BOOL "Disable Mbed TLS tests in the title build" FORCE)
set(ENABLE_PROGRAMS OFF CACHE BOOL "Disable Mbed TLS utility executables" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "Build Mbed TLS statically" FORCE)
add_subdirectory("${OW_MBEDTLS_XENON_ROOT}" "${CMAKE_CURRENT_BINARY_DIR}/mbedtls-xenon")
set(MBEDTLS_INCLUDE_DIR "${OW_MBEDTLS_XENON_ROOT}/include")
set(MBEDTLS_LIBRARY mbedtls)
set(MBEDX509_LIBRARY mbedx509)
set(MBEDCRYPTO_LIBRARY mbedcrypto)

set(BUILD_CURL_EXE OFF CACHE BOOL "Do not build the curl command-line tool" FORCE)
set(BUILD_STATIC_LIBS ON CACHE BOOL "Build libcurl statically" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "Build libcurl statically" FORCE)
set(BUILD_TESTING OFF CACHE BOOL "Disable curl tests" FORCE)
set(BUILD_EXAMPLES OFF CACHE BOOL "Disable curl examples" FORCE)
set(CURL_DISABLE_INSTALL ON CACHE BOOL "Do not install libcurl from the title build" FORCE)
set(CURL_USE_MBEDTLS ON CACHE BOOL "Use the XSDK Mbed TLS backend" FORCE)
# Keep the XSDK curl preset's CMake-package discovery enabled. Mbed TLS's
# exported targets carry its exact configuration (including MBEDTLS_USER_CONFIG_FILE).
add_subdirectory("${OW_CURL_XENON_ROOT}" "${CMAKE_CURRENT_BINARY_DIR}/curl-xenon")
if(NOT TARGET CURL::libcurl)
    message(FATAL_ERROR "The XSDK libcurl target was not created")
endif()

# Ship public trust roots beside the XEX. The game enables peer and hostname
# verification against this file; a missing CA bundle must not disable TLS checks.
set(OW_XBOX_CA_BUNDLE "${OW_MBEDTLS_XENON_ROOT}/programs/xsdk/cacert.pem")
if(NOT EXISTS "${OW_XBOX_CA_BUNDLE}")
    message(FATAL_ERROR "XSDK CA bundle missing: ${OW_XBOX_CA_BUNDLE}")
endif()
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/assets")
configure_file("${OW_XBOX_CA_BUNDLE}" "${CMAKE_CURRENT_BINARY_DIR}/assets/cacert.pem" COPYONLY)

set(OW_BOX2D_ROOT "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/box2d")

set(BUILD_TESTS OFF CACHE BOOL "Do not build Cocos test applications" FORCE)
set(BUILD_LUA_LIBS OFF CACHE BOOL "Do not build Lua bindings for Xbox" FORCE)
set(BUILD_JS_LIBS OFF CACHE BOOL "Do not build JS bindings for Xbox" FORCE)
set(BUILD_EDITOR_COCOSBUILDER OFF CACHE BOOL "Do not build unused CocosBuilder tools" FORCE)
set(BUILD_EDITOR_COCOSTUDIO OFF CACHE BOOL "Do not build unused CocosStudio tools" FORCE)
set(BUILD_EDITOR_SPINE OFF CACHE BOOL "Do not build unused Cocos Spine tools" FORCE)
set(BUILD_EXTENSIONS ON CACHE BOOL "Build Cocos GUI extensions used by OpenWheels" FORCE)
add_subdirectory("${OW_COCOS_ROOT}" "${CMAKE_CURRENT_BINARY_DIR}/cocos-engine")
# The Cocos 2D camera references these two math primitives even though the
# game does not enable the 3D scene module. Compile only the required sources.
target_sources(cocos2d PRIVATE
    "${OW_COCOS_ROOT}/cocos/3d/CCFrustum.cpp"
    "${OW_COCOS_ROOT}/cocos/3d/CCPlane.cpp"
)
# The patched Linux GL header is declaration-only. Active rendering is routed
# through OpenWheelsXboxRenderer; never link GLEW/OpenGL/X11 on the console.
target_include_directories(cocos2d BEFORE PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}/cocos-shim"
    "${CMAKE_CURRENT_LIST_DIR}/../src"
    "${OW_BOX2D_ROOT}"
    "${OW_XBOX360_DEPS_ROOT}/zlib"
    "${OW_XBOX360_DEPS_ROOT}/libpng"
    # libpng generates pnglibconf.h in its binary directory.
    "${CMAKE_CURRENT_BINARY_DIR}/xbox-deps/libpng"
    "${OW_XBOX360_DEPS_ROOT}/libjpeg-turbo"
    # libjpeg-turbo generates jconfig.h in its binary directory.
    "${CMAKE_CURRENT_BINARY_DIR}/xbox-deps/libjpeg-turbo"
    # Cocos' Chipmunk integration includes both public and private headers.
    "${OW_COCOS_ROOT}/external/chipmunk/include"
    "${OW_COCOS_ROOT}/external/chipmunk/src"
    "${OW_XBOX360_DEPS_ROOT}/freetype/include"
    "${CMAKE_CURRENT_BINARY_DIR}/xbox-deps/freetype/include"
    "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/FAudio-xenon/include"
    "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/SDL-xenon/include"
)
target_compile_definitions(cocos2d PRIVATE
    ${OW_COCOS_ABI_DEFINITIONS}
)
# Cocos' own target uses the plain target_link_libraries signature.
target_link_libraries(cocos2d
    freetype
    zlibstatic
    png_static
    jpeg-static
    CURL::libcurl
)
target_compile_options(cocos2d PRIVATE
    -ffp-contract=off
    -fno-fast-math
    -Wno-deprecated-declarations
)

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

# Match the root desktop build: replace Cocos' stock ext_box2d dependency with
# the patched OpenWheels solver so the game and Cocos physics share one ABI and
# the same browser-game compatibility rules.
if(TARGET external)
    foreach(property LINK_LIBRARIES INTERFACE_LINK_LIBRARIES)
        get_target_property(ow_external_libs external ${property})
        if(ow_external_libs)
            list(TRANSFORM ow_external_libs REPLACE "^ext_box2d$" "OpenWheelsBox2D")
            set_property(TARGET external PROPERTY ${property} "${ow_external_libs}")
        endif()
    endforeach()
else()
    message(FATAL_ERROR "Cocos external target missing; cannot select patched OpenWheels Box2D")
endif()

target_compile_options(OpenWheelsBox2D PRIVATE
    -ffp-contract=off
    -fno-fast-math
)

# The online level protocol uses the legacy Blowfish-CBC record format.
# Build only the required OpenSSL 1.1.1w Blowfish subset with the XSDK compiler.
set(OW_BLOWFISH_ROOT "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/blowfish")
add_library(OpenWheelsXboxBlowfish STATIC
    "${OW_BLOWFISH_ROOT}/src/bf_enc.c"
    "${OW_BLOWFISH_ROOT}/src/bf_skey.c"
)
target_include_directories(OpenWheelsXboxBlowfish
    PUBLIC "${OW_BLOWFISH_ROOT}/include"
    PRIVATE "${OW_BLOWFISH_ROOT}/src"
)

# Compile the controller provider against the same input abstraction used by the game.
# The resulting object is linked into OpenWheelsXboxGame and the probe.
add_library(OpenWheelsXboxPlatformAdapters OBJECT
    "${CMAKE_CURRENT_LIST_DIR}/../src/platform/xbox360/XboxGamepad.cpp"
)
target_sources(OpenWheelsXboxPlatformAdapters PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}/../src/platform/xbox360/XboxRuntimeCompat.cpp"
)

# The Xenos renderer and Cocos command bridge are one reusable static library.
# Its shader header is generated for this target and is shared by the diagnostic
# probe and the complete Cocos game executable.
add_library(OpenWheelsXboxRenderer STATIC
    "${CMAKE_CURRENT_LIST_DIR}/../src/platform/xbox360/XboxRenderer.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/platform/xbox360/XboxCocosRendererBridge.cpp"
)
target_include_directories(OpenWheelsXboxRenderer PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}/cocos-shim"
    "${CMAKE_CURRENT_LIST_DIR}/../src"
    "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/cocos2d-x"
    "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/cocos2d-x/cocos"
    "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/cocos2d-x/cocos/platform"
    "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/cocos2d-x/cocos/platform/linux"
    "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/cocos2d-x/cocos/base"
    "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/cocos2d-x/external"
)
target_compile_definitions(OpenWheelsXboxRenderer PRIVATE
    ${OW_COCOS_ABI_DEFINITIONS}
)
target_compile_options(OpenWheelsXboxRenderer PRIVATE
    -Wall
    -Wextra
    -Werror
    -ffp-contract=off
    -fno-fast-math
)
xsdk_add_shaders(OpenWheelsXboxRenderer
    ow_quad.vert
    ow_quad.frag
    ow_textured.vert
    ow_textured.frag
)
target_include_directories(OpenWheelsXboxPlatformAdapters PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}/cocos-shim"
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
    # GCC diagnoses Cocos 3.17's legacy Vector<T>() spelling under its
    # C++20 compatibility warning even with this target compiled as C++14.
    -Wno-error=template-id-cdtor
    -ffp-contract=off
    -fno-fast-math
)

# Keep the XAM save adapter separate from the gamepad core. Both objects are
# included in the full game; the probe links storage for its mount/flush check.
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

# Compile the FAudio-backed Cocos AudioEngine platform implementation. SDL3
# and FAudio are linked statically; no desktop FMOD/OpenAL backend is used.
add_library(OpenWheelsXboxAudio OBJECT
    "${CMAKE_CURRENT_LIST_DIR}/../src/platform/xbox360/XboxAudioEngine.cpp"
)
target_include_directories(OpenWheelsXboxAudio PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}/cocos-shim"
    "${CMAKE_CURRENT_LIST_DIR}/../src"
    "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/cocos2d-x"
    "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/cocos2d-x/cocos"
    "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/cocos2d-x/cocos/platform"
    "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/cocos2d-x/cocos/base"
    "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/cocos2d-x/cocos/audio/include"
    "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/FAudio-xenon/include"
    "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/FAudio-xenon/src"
    "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/SDL-xenon/include"
)
target_compile_definitions(OpenWheelsXboxAudio PRIVATE
    ${OW_COCOS_ABI_DEFINITIONS}
)
target_compile_options(OpenWheelsXboxAudio PRIVATE
    -Wall
    -Wextra
    -ffp-contract=off
    -fno-fast-math
)
target_link_libraries(OpenWheelsXboxAudio PRIVATE FAudio-static)

# Compile the application entry and complete platform-neutral game/editor
# source tree against Cocos 3.17.2. The final executable links this object
# library with the Xbox renderer, platform adapters, audio, storage and Cocos.
# Compile the complete platform-neutral OpenWheels source tree, not only
# selected smoke-test translation units. Platform-specific desktop/mobile
# entry points are excluded; the Xbox adapters are compiled in their dedicated
# targets below.
file(GLOB_RECURSE OW_XBOX_GAME_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_LIST_DIR}/../src/*.cpp"
)
list(FILTER OW_XBOX_GAME_SOURCES EXCLUDE REGEX
    "/src/platform/(android|desktop|ios|linux|mac|unix|win32)/")
list(FILTER OW_XBOX_GAME_SOURCES EXCLUDE REGEX
    "/src/platform/xbox360/")
list(FILTER OW_XBOX_GAME_SOURCES EXCLUDE REGEX
    "/src/platform/debug/WorldDump\\.cpp$")

file(GLOB OW_XBOX_GAME_INCLUDE_DIRS LIST_DIRECTORIES true
    "${CMAKE_CURRENT_LIST_DIR}/../src/game/*"
    "${CMAKE_CURRENT_LIST_DIR}/../src/editor/*"
)
list(FILTER OW_XBOX_GAME_INCLUDE_DIRS INCLUDE REGEX
    "/src/(game|editor)/[^/]+$"
)

# Match the mobile game's bionic rand()/srand() sequence for reconstructed
# gameplay code; the implementation is compiled from src/platform/compat.
set(OW_XBOX_GAME_TUS ${OW_XBOX_GAME_SOURCES})
list(FILTER OW_XBOX_GAME_TUS INCLUDE REGEX "/src/game/.*\\.cpp$")
if(OW_XBOX_GAME_TUS)
    set_source_files_properties(${OW_XBOX_GAME_TUS} PROPERTIES COMPILE_OPTIONS
        "-include;${CMAKE_CURRENT_LIST_DIR}/../src/platform/compat/BionicRand.h")
endif()

add_library(OpenWheelsXboxGameCore OBJECT
    "${CMAKE_CURRENT_LIST_DIR}/game_main.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/platform/xbox360/XboxApplication.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/platform/xbox360/XboxTilt.cpp"
    ${OW_XBOX_GAME_SOURCES}
)
target_include_directories(OpenWheelsXboxGameCore PRIVATE
    "${OW_BLOWFISH_ROOT}/include"
    "${CMAKE_CURRENT_LIST_DIR}/cocos-shim"
    "${CMAKE_CURRENT_LIST_DIR}/../src"
    "${CMAKE_CURRENT_LIST_DIR}/../src/net"
    "${CMAKE_CURRENT_LIST_DIR}/../src/platform/stubs"
    "${CMAKE_CURRENT_LIST_DIR}/../thirdparty"
    "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/box2d"
    "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/cocos2d-x"
    "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/cocos2d-x/cocos"
    "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/cocos2d-x/cocos/platform"
    "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/cocos2d-x/cocos/platform/linux"
    "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/cocos2d-x/cocos/base"
    "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/cocos2d-x/cocos/audio/include"
    "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/cocos2d-x/extensions"
    "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/cocos2d-x/external"
    "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/FAudio-xenon/include"
    "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/FAudio-xenon/src"
    ${OW_XBOX_GAME_INCLUDE_DIRS}
)
target_compile_definitions(OpenWheelsXboxGameCore PRIVATE
    ${OW_COCOS_ABI_DEFINITIONS}
)
target_link_libraries(OpenWheelsXboxGameCore PRIVATE FAudio-static OpenWheelsBox2D zlibstatic)
target_compile_options(OpenWheelsXboxGameCore PRIVATE
    -Wall
    -Wextra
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
    "${CMAKE_CURRENT_LIST_DIR}/../src/platform/xbox360/XboxTextInput.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../src/platform/xbox360/XboxEditBoxImpl.cpp"
)
target_include_directories(OpenWheelsXboxCocosPlatform PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}/cocos-shim"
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
    ${OW_COCOS_ABI_DEFINITIONS}
)
target_compile_options(OpenWheelsXboxCocosPlatform PRIVATE
    -ffp-contract=off
    -fno-fast-math
    -Wno-deprecated-declarations
)

# The game-core object target above includes AppDelegate, the Xbox entry point,
# and all non-desktop game/editor sources. No duplicate app/entry object targets.

# Link the real Cocos runtime, game sources and Xbox platform adapters.
# OpenWheelsXboxProbe remains a separate diagnostic title and is not the game.
add_executable(OpenWheelsXboxGame
    $<TARGET_OBJECTS:OpenWheelsXboxGameCore>
    $<TARGET_OBJECTS:OpenWheelsXboxAudio>
    $<TARGET_OBJECTS:OpenWheelsXboxPlatformAdapters>
    $<TARGET_OBJECTS:OpenWheelsXboxStorage>
    $<TARGET_OBJECTS:OpenWheelsXboxCocosPlatform>
)
target_link_libraries(OpenWheelsXboxGame PRIVATE
    cocos2d
    OpenWheelsXboxRenderer
    OpenWheelsBox2D
    OpenWheelsXboxBlowfish
    FAudio-static
    zlibstatic
)
xsdk_add_xex(OpenWheelsXboxGame
    TITLE_ID 0x4F57474D
    NAME "OpenWheels"
    VERSION 0.1.0.0
)

add_executable(OpenWheelsXboxProbe
    main.cpp
)

target_compile_options(OpenWheelsXboxProbe PRIVATE
    -Wall
    -Wextra
    -Werror
)
target_include_directories(OpenWheelsXboxProbe PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}/../src"
    "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/FAudio-xenon/include"
)
target_sources(OpenWheelsXboxProbe PRIVATE
    $<TARGET_OBJECTS:OpenWheelsXboxStorage>
)
target_link_libraries(OpenWheelsXboxProbe PRIVATE
    OpenWheelsBox2D
    OpenWheelsXboxRenderer
    FAudio-static
)

# A distinct title ID keeps this diagnostic executable's save namespace
# separate from any future OpenWheels game title.

xsdk_add_xex(OpenWheelsXboxProbe
    TITLE_ID 0x4F575850
    NAME "OpenWheels Xbox Probe"
    VERSION 0.1.0.0
)

# A non-graphics runtime probe isolates services that do not require Xenos
# command submission. This lets Xenia exercise Box2D, XAM storage, FAudio and
# controller polling independently of the direct hardware command processor.
add_executable(OpenWheelsXboxRuntimeProbe runtime_probe.cpp)
target_compile_options(OpenWheelsXboxRuntimeProbe PRIVATE
    -Wall
    -Wextra
    -Werror
    -ffp-contract=off
    -fno-fast-math
)
target_include_directories(OpenWheelsXboxRuntimeProbe PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}/../src"
    "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/box2d"
    "${CMAKE_CURRENT_LIST_DIR}/../thirdparty/FAudio-xenon/include"
)
target_sources(OpenWheelsXboxRuntimeProbe PRIVATE
    $<TARGET_OBJECTS:OpenWheelsXboxStorage>
)
target_link_libraries(OpenWheelsXboxRuntimeProbe PRIVATE
    OpenWheelsBox2D
    FAudio-static
)
xsdk_add_xex(OpenWheelsXboxRuntimeProbe
    TITLE_ID 0x4F575250
    NAME "OpenWheels Xbox Runtime Probe"
    VERSION 0.1.0.0
)
