#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
mkdir -p build-switch/host-tests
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
/usr/bin/g++ -std=c++20 -O2 -Wall -Wextra -Werror -pthread \
    -Isrc -Ithird_party/ihslib/include -Ithird_party/ihslib/src \
    src/core/config.cpp src/core/i18n.cpp src/core/logger.cpp src/video/nal_inspector.cpp \
    tests/main.cpp tests/test_config.cpp tests/test_i18n_logger.cpp \
    tests/test_video_fec.cpp tests/test_artifacts_contracts.cpp \
    build-switch/host-tests/fec_decoder.o \
    build-switch/host-tests/ihs_ip_posix.o \
    build-switch/host-tests/discovery.pb-c.o \
    build-switch/host-tests/discovery.o \
    -lprotobuf-c \
    -o build-switch/host-tests/switchlink_tests
exec build-switch/host-tests/switchlink_tests
