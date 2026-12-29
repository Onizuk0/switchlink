cmake_minimum_required(VERSION 3.22)
project(switchlink VERSION 1.7.0 LANGUAGES C CXX)
set(SWITCHLINK_CHANNEL "alpha") # alpha, beta or empty for a stable release
set(SWITCHLINK_VERSION "v${PROJECT_VERSION}")
if(SWITCHLINK_CHANNEL)
    if(NOT SWITCHLINK_CHANNEL MATCHES "^(alpha|beta)$")
        message(FATAL_ERROR "Unknown SwitchLink release channel")
    endif()
    string(APPEND SWITCHLINK_VERSION "-${SWITCHLINK_CHANNEL}")
endif()
string(LENGTH "${SWITCHLINK_VERSION}" version_length)
if(version_length GREATER 15)
    message(FATAL_ERROR "SwitchLink version must fit the NACP display version field")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)

foreach(dependency ihslib/CMakeLists.txt protobuf-c/protobuf-c/protobuf-c.c)
    if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/${dependency}")
        message(FATAL_ERROR "Missing ${dependency}. Run git submodule update --init --recursive.")
    endif()
endforeach()
find_package(Git REQUIRED)
execute_process(COMMAND "${GIT_EXECUTABLE}" rev-parse --short=10 HEAD
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    OUTPUT_VARIABLE SWITCHLINK_REVISION OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
if(NOT SWITCHLINK_REVISION)
    set(SWITCHLINK_REVISION "—")
elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/.git/HEAD")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS .git/HEAD)
    file(READ "${CMAKE_CURRENT_SOURCE_DIR}/.git/HEAD" head_ref)
    if(head_ref MATCHES "^ref: ([^\n]+)")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ".git/${CMAKE_MATCH_1}")
    endif()
endif()
# Upgrade an already-patched 1.4.1 / 1.5.1 dependency before checking the full patch.
# A clean checkout or an upgraded dependency does not match these hunks.
foreach(ihslib_upgrade IN ITEMS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/ihslib-high-fps-upgrade.patch"
                                "${CMAKE_CURRENT_SOURCE_DIR}/third_party/ihslib-stability-upgrade.patch"
                                "${CMAKE_CURRENT_SOURCE_DIR}/third_party/ihslib-security-upgrade.patch"
                                "${CMAKE_CURRENT_SOURCE_DIR}/third_party/ihslib-game-icon-upgrade.patch"
                                "${CMAKE_CURRENT_SOURCE_DIR}/third_party/ihslib-pin-retry-upgrade.patch"
                                "${CMAKE_CURRENT_SOURCE_DIR}/third_party/ihslib-bridge-upgrade.patch"
                                "${CMAKE_CURRENT_SOURCE_DIR}/third_party/ihslib-rumble-upgrade.patch")
    execute_process(
        COMMAND "${GIT_EXECUTABLE}" apply --check --directory=third_party/ihslib "${ihslib_upgrade}"
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
        RESULT_VARIABLE ihslib_upgrade_needed ERROR_QUIET
    )
    if(ihslib_upgrade_needed EQUAL 0)
        execute_process(
            COMMAND "${GIT_EXECUTABLE}" apply --directory=third_party/ihslib "${ihslib_upgrade}"
            WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
            COMMAND_ERROR_IS_FATAL ANY
        )
    endif()
endforeach()
foreach(ihslib_patch IN ITEMS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/ihslib-switchlink.patch"
                              "${CMAKE_CURRENT_SOURCE_DIR}/third_party/ihslib-asl.patch")
    execute_process(
        COMMAND "${GIT_EXECUTABLE}" apply --reverse --check --directory=third_party/ihslib "${ihslib_patch}"
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
        RESULT_VARIABLE ihslib_patched ERROR_QUIET
    )
    if(NOT ihslib_patched EQUAL 0)
        execute_process(
            COMMAND "${GIT_EXECUTABLE}" apply --directory=third_party/ihslib "${ihslib_patch}"
            WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
            COMMAND_ERROR_IS_FATAL ANY
        )
    endif()
endforeach()

find_package(PkgConfig REQUIRED)
pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2)
pkg_check_modules(SDL2_TTF REQUIRED IMPORTED_TARGET SDL2_ttf)
pkg_check_modules(FFMPEG REQUIRED IMPORTED_TARGET libavcodec libavutil libswscale)
pkg_check_modules(OPUS REQUIRED IMPORTED_TARGET opus)

find_program(UAM_COMPILER uam HINTS /opt/devkitpro/tools/bin NO_CMAKE_FIND_ROOT_PATH REQUIRED)
find_library(DEKO3D_LIB deko3d REQUIRED)

# Compile deko3d GLSL shaders -> .dksh -> embedded C arrays
set(EMBEDDED_SHADERS "")
foreach(stage vert frag)
    set(src_shader "${CMAKE_CURRENT_SOURCE_DIR}/src/ui/shaders/quad.${stage}")
    set(dksh_file "${CMAKE_CURRENT_BINARY_DIR}/quad_${stage}.dksh")
    set(c_file "${CMAKE_CURRENT_BINARY_DIR}/quad_${stage}.c")
    add_custom_command(
        OUTPUT "${dksh_file}"
        COMMAND "${UAM_COMPILER}" -s ${stage} -o "${dksh_file}" "${src_shader}"
        DEPENDS "${src_shader}"
        VERBATIM
    )
    add_custom_command(
        OUTPUT "${c_file}"
        COMMAND "${CMAKE_COMMAND}" -DINPUT=${dksh_file} -DOUTPUT=${c_file} -DSYMBOL=sl_quad_${stage}
                -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedBinary.cmake"
        DEPENDS "${dksh_file}" "${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedBinary.cmake"
        VERBATIM
    )
    list(APPEND EMBEDDED_SHADERS "${c_file}")
endforeach()

# 1. Static protobuf-c from submodule
add_library(protobuf-c-static STATIC
    third_party/protobuf-c/protobuf-c/protobuf-c.c
)
target_include_directories(protobuf-c-static PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/protobuf-c
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/protobuf-c/protobuf-c
)

set(PROTOBUF_C_FOUND TRUE)
set(PROTOBUF_C_INCLUDEDIR ${CMAKE_CURRENT_SOURCE_DIR}/third_party/protobuf-c)
set(PROTOBUF_C_LIBRARIES protobuf-c-static)

# 2. MbedTLS & SDL2 variables for ihslib
set(SDL2_FOUND TRUE)
set(SDL2_LIBRARIES PkgConfig::SDL2)

find_path(MBEDTLS_INCLUDE_DIRS mbedtls/pk.h)
find_library(MBEDCRYPTO_LIBRARY curl
    jpeg
    mbedtls
    mbedx509
    mbedcrypto
    z)
if(MBEDTLS_INCLUDE_DIRS AND MBEDCRYPTO_LIBRARY)
    set(MBEDTLS_FOUND TRUE)
endif()

add_subdirectory(third_party/ihslib)
target_compile_definitions(ihslib PRIVATE MBEDTLS_ALLOW_PRIVATE_ACCESS)

add_library(switchlink_core STATIC
    src/core/logger.cpp
    src/core/release_updater.cpp
    src/core/config.cpp
    src/core/i18n.cpp
    src/core/cover_loader.cpp
    src/core/ui_sounds.cpp
    src/core/shortcut_options.cpp
    src/core/shortcut_package.cpp
    src/core/game_icon.cpp
    src/core/icon_source.cpp
    src/core/game_shortcuts.cpp
    src/core/shortcut_installer.cpp
    src/core/shortcut_template.c
    src/core/platform.cpp
    src/video/nal_inspector.cpp
    src/video/video_decoder.cpp
    src/bridge/protocol.cpp
    src/bridge/rendezvous.cpp
    src/bridge/transport.cpp
    src/stream/steam_client.cpp
)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS cmake/shortcut_characters.py)
execute_process(COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/cmake/shortcut_characters.py"
    "${CMAKE_CURRENT_BINARY_DIR}" COMMAND_ERROR_IS_FATAL ANY)
target_include_directories(switchlink_core PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
target_include_directories(switchlink_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_definitions(switchlink_core PUBLIC
    SWITCHLINK_VERSION="${SWITCHLINK_VERSION}" SWITCHLINK_REVISION="${SWITCHLINK_REVISION}")
target_link_libraries(switchlink_core PUBLIC
    PkgConfig::FFMPEG
    PkgConfig::OPUS
    PkgConfig::SDL2
    ihslib
    ihslib-hid-sdl
)
target_compile_options(switchlink_core PRIVATE -Wall -Wextra -Werror -Wno-unknown-pragmas)

add_executable(switchlink
    src/main.cpp
    src/ui/deko_renderer.cpp
    src/ui/app_ui.cpp
    src/ui/shortcut_editor.cpp
    ${EMBEDDED_SHADERS}
)
target_link_libraries(switchlink PRIVATE
    switchlink_core
    PkgConfig::SDL2
    PkgConfig::SDL2_TTF
    ${DEKO3D_LIB}
)
target_compile_options(switchlink PRIVATE -Wall -Wextra -Werror -Wno-unknown-pragmas)

file(GLOB switchlink_art CONFIGURE_DEPENDS assets/icons/*.png assets/qr/*.png)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    cmake/prepare_assets.py assets/ico_64x64_nobg.png assets/ico_512x512.png
    ${switchlink_art})
execute_process(COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/cmake/prepare_assets.py"
    "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}" COMMAND_ERROR_IS_FATAL ANY)

nx_generate_nacp(switchlink.nacp
    NAME "SwitchLink"
    AUTHOR "ixenet"
    VERSION "${SWITCHLINK_VERSION}"
)
nx_create_nro(switchlink
    NACP switchlink.nacp
    ICON "${CMAKE_CURRENT_BINARY_DIR}/icon_256.jpg"
    ROMFS "${CMAKE_CURRENT_BINARY_DIR}/romfs"
)

target_link_libraries(switchlink_core PUBLIC curl jpeg png mbedtls mbedx509 mbedcrypto z)

add_custom_target(switchlink_tests ALL
    COMMAND "${CMAKE_CURRENT_SOURCE_DIR}/tests/run_tests.sh"
    DEPENDS switchlink_nro
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    COMMENT "Running SwitchLink automated host test suite"
    USES_TERMINAL
)

add_custom_target(switchlink_installers ALL
    COMMAND "${CMAKE_CURRENT_SOURCE_DIR}/installer/build_installers.sh"
    DEPENDS switchlink_tests switchlink_nro
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    COMMENT "Packaging portable Linux and Windows installers with latest switchlink.nro"
    USES_TERMINAL
)
