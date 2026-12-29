#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
mkdir -p build-switch/host-tests
python3 cmake/shortcut_characters.py build-switch
python3 tests/test_rumble_worker.py
python3 tests/test_settings.py
/usr/bin/gcc -std=c11 -O2 -Wall -Wextra -Werror \
    -Ithird_party/ihslib/include -Ithird_party/ihslib/src \
    -c third_party/ihslib/src/session/channels/fec_decoder.c \
    -o build-switch/host-tests/fec_decoder.o
/usr/bin/gcc -D_POSIX_C_SOURCE=200809L -std=c11 -O2 -Wall -Wextra -Werror \
    -Ithird_party/ihslib/include -Ithird_party/ihslib/src \
    -c third_party/ihslib/src/platforms/ihs_ip_posix.c \
    -o build-switch/host-tests/ihs_ip_posix.o
/usr/bin/gcc -std=c11 -O2 -Wall -Wextra \
    -Ithird_party/ihslib/include -Ithird_party/ihslib/src \
    -c third_party/ihslib/src/protobuf/discovery.pb-c.c \
    -o build-switch/host-tests/discovery.pb-c.o
/usr/bin/gcc -std=c11 -O2 -Wall -Wextra -Werror \
    -Ithird_party/ihslib/include -Ithird_party/ihslib/src \
    -c third_party/ihslib/src/client/discovery.c \
    -o build-switch/host-tests/discovery.o
for src in ihs_ip client/authorization; do
    /usr/bin/gcc -std=c11 -O2 -Wall -Wextra -Werror -Wno-unknown-pragmas \
        -Ithird_party/ihslib/include -Ithird_party/ihslib/src \
        -c "third_party/ihslib/src/$src.c" -o "build-switch/host-tests/${src##*/}.o"
done
/usr/bin/gcc -std=c11 -O2 -Wall \
    -Ithird_party/ihslib/include -Ithird_party/ihslib/src \
    -c third_party/ihslib/src/ihs_buffer.c \
    -o build-switch/host-tests/ihs_buffer.o
/usr/bin/gcc -std=c11 -O2 -Wall -Wextra -Werror \
    -Ithird_party/ihslib/include -Ithird_party/ihslib/src \
    -c third_party/ihslib/src/ihs_queue.c \
    -o build-switch/host-tests/ihs_queue.o
/usr/bin/gcc -std=c11 -O2 -Wall -Wextra -Werror \
    -Ithird_party/ihslib/include -Ithird_party/ihslib/src \
    -c third_party/ihslib/src/session/frame.c \
    -o build-switch/host-tests/frame.o
/usr/bin/gcc -std=c11 -O2 -Wall -Wextra -Werror \
    -Ithird_party/ihslib/include -Ithird_party/ihslib/src \
    -c third_party/ihslib/src/session/window.c \
    -o build-switch/host-tests/window.o
/usr/bin/gcc -std=c11 -O2 -Wall -Wextra -Werror \
    -Ithird_party/ihslib/include -Ithird_party/ihslib/src \
    -c third_party/ihslib/src/crc32c.c \
    -o build-switch/host-tests/crc32c.o
/usr/bin/gcc -D_POSIX_C_SOURCE=200809L -std=c11 -O2 -Wall -Wextra -Werror -Wno-parentheses \
    -Ithird_party/ihslib/include -Ithird_party/ihslib/src \
    -c third_party/ihslib/src/session/packet.c \
    -o build-switch/host-tests/packet.o
/usr/bin/gcc -DMBEDTLS_ALLOW_PRIVATE_ACCESS -std=c11 -O2 -Wall -Wextra -Werror \
    -Ithird_party/ihslib/include -Ithird_party/ihslib/src \
    -c third_party/ihslib/src/crypto/impl_mbedtls.c \
    -o build-switch/host-tests/impl_mbedtls.o
/usr/bin/gcc -DMBEDTLS_ALLOW_PRIVATE_ACCESS -std=c11 -O2 -Wall -Wextra -Werror -Wno-unknown-pragmas \
    -Ithird_party/ihslib/include -Ithird_party/ihslib/src \
    -c third_party/ihslib/src/session/frame_crypto.c \
    -o build-switch/host-tests/frame_crypto.o
/usr/bin/gcc -std=c11 -O2 -c src/core/shortcut_template.c -o build-switch/host-tests/shortcut_template.o
/usr/bin/g++ -std=c++20 -O2 -Wall -Wextra -Werror -Wno-unknown-pragmas -pthread \
    -Isrc -Ibuild-switch -Ithird_party/ihslib/include -Ithird_party/ihslib/src \
    src/core/config.cpp src/core/i18n.cpp src/core/logger.cpp src/video/nal_inspector.cpp \
    src/core/shortcut_options.cpp src/core/shortcut_package.cpp src/core/game_icon.cpp src/core/icon_source.cpp src/core/cover_loader.cpp tests/test_shortcuts.cpp build-switch/host-tests/shortcut_template.o \
    src/bridge/protocol.cpp src/bridge/rendezvous.cpp src/bridge/transport.cpp tests/test_bridge.cpp \
    tests/main.cpp tests/test_client.cpp tests/test_config.cpp tests/test_i18n_logger.cpp tests/test_release.cpp \
    tests/test_video_fec.cpp tests/test_artifacts_contracts.cpp tests/test_stability.cpp \
    build-switch/host-tests/fec_decoder.o \
    build-switch/host-tests/ihs_ip_posix.o \
    build-switch/host-tests/discovery.pb-c.o \
    build-switch/host-tests/ihs_ip.o build-switch/host-tests/authorization.o \
    build-switch/host-tests/discovery.o \
    build-switch/host-tests/ihs_buffer.o \
    build-switch/host-tests/ihs_queue.o \
    build-switch/host-tests/frame.o \
    build-switch/host-tests/window.o \
    build-switch/host-tests/crc32c.o \
    build-switch/host-tests/packet.o \
    build-switch/host-tests/impl_mbedtls.o \
    build-switch/host-tests/frame_crypto.o \
    -lprotobuf-c -lmbedtls -lmbedx509 -lmbedcrypto -lcurl -lpng -ljpeg -lz \
    -o build-switch/host-tests/switchlink_tests
exec build-switch/host-tests/switchlink_tests
