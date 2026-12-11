#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

mkdir -p build-switch/installer dist

# 1. Embed fresh build-switch/switchlink.nro + system font for Linux SDL2 AppImage
python3 - << 'PYEOF'
import os, subprocess
font_candidates = [
    "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
    "/usr/share/fonts/TTF/DejaVuSans.ttf",
    "/usr/share/fonts/noto/NotoSans-Regular.ttf",
    "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
]
font_path = next((p for p in font_candidates if os.path.exists(p)), None)
if not font_path:
    font_path = subprocess.check_output(["fc-match", "-f", "%{file}", "sans-serif"]).decode().strip()

def write_c_blob(in_path, out_c, sym):
    data = open(in_path, "rb").read()
    with open(out_c, "w") as f:
        f.write(f"#include <stddef.h>\nconst unsigned char {sym}[] = {{\n")
        for i in range(0, len(data), 32):
            f.write(",".join(str(b) for b in data[i:i+32]) + ",\n")
        f.write(f"}};\nconst size_t {sym}_size = sizeof({sym});\n")

write_c_blob("build-switch/switchlink.nro", "build-switch/installer/embedded_nro.c", "sl_embedded_nro")
if not os.path.exists("build-switch/installer/embedded_font.o"):
    write_c_blob(font_path, "build-switch/installer/embedded_font.c", "sl_embedded_font")
cjk_path = "/usr/share/fonts/opentype/noto/NotoSansCJK-Light.ttc"
if not os.path.exists(cjk_path): cjk_path = font_path
if not os.path.exists("build-switch/installer/embedded_cjk_font.o"):
    write_c_blob(cjk_path, "build-switch/installer/embedded_cjk_font.c", "sl_embedded_cjk_font")
PYEOF

/usr/bin/gcc -O2 -c build-switch/installer/embedded_nro.c -o build-switch/installer/embedded_nro.o
if [ ! -f build-switch/installer/embedded_font.o ]; then
    /usr/bin/gcc -O2 -c build-switch/installer/embedded_font.c -o build-switch/installer/embedded_font.o
fi
if [ ! -f build-switch/installer/embedded_cjk_font.o ]; then
    /usr/bin/gcc -O2 -c build-switch/installer/embedded_cjk_font.c -o build-switch/installer/embedded_cjk_font.o
fi

APPDIR="build-switch/installer/AppDir"
rm -rf "$APPDIR"
mkdir -p "$APPDIR/usr/bin" "$APPDIR/usr/lib"

/usr/bin/g++ -std=c++20 -O2 -Wall -Wextra \
    -static-libstdc++ -static-libgcc -Wl,-rpath,'$ORIGIN/../lib' \
    installer/linux_installer.cpp \
    build-switch/installer/embedded_nro.o \
    build-switch/installer/embedded_font.o \
    build-switch/installer/embedded_cjk_font.o \
    $(pkg-config --cflags --libs sdl2 SDL2_ttf libmtp) \
    -o "$APPDIR/usr/bin/switchlink-installer"

# Bundle non-core shared libs (SDL2, SDL2_ttf, freetype, harfbuzz, bz2, pulse, etc.)
EXCLUDE_RE='^(linux-vdso|ld-linux|libc|libm|libdl|librt|libpthread|libresolv|libgcc_s|libstdc\+\+|libX11|libX11-xcb|libxcb|libXext|libXau|libXdmcp|libdrm|libgbm|libGL|libEGL|libwayland-|libasound|libdbus-1|libsystemd|libudev|libcap|libglib-2\.0|libgobject-2\.0|libgio-2\.0|libffi|libpcre2-8|libz|libexpat)\.so'
ldd "$APPDIR/usr/bin/switchlink-installer" | awk '/=> \// {print $1, $3}' | while read -r soname path; do
    if ! echo "$soname" | grep -qE "$EXCLUDE_RE"; then
        cp -L "$path" "$APPDIR/usr/lib/$soname"
    fi
done

cp -f assets/ico_512x512.png "$APPDIR/switchlink-installer.png"
ln -sf switchlink-installer.png "$APPDIR/.DirIcon"
cat << 'DESK' > "$APPDIR/switchlink-installer.desktop"
[Desktop Entry]
Type=Application
Name=SwitchLink Installer
Exec=switchlink-installer
Icon=switchlink-installer
Categories=Utility;
Terminal=false
DESK
cat << 'APPRUN' > "$APPDIR/AppRun"
#!/bin/sh
HERE="$(dirname "$(readlink -f "$0")")"
export SL_ORIG_LD_LIBRARY_PATH="${LD_LIBRARY_PATH:-}"
export LD_LIBRARY_PATH="$HERE/usr/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
exec "$HERE/usr/bin/switchlink-installer" "$@"
APPRUN
chmod +x "$APPDIR/AppRun" "$APPDIR/usr/bin/switchlink-installer"

RUNTIME="build-switch/installer/runtime-x86_64"
if [ ! -f "$RUNTIME" ]; then
    curl -fL "https://github.com/AppImage/type2-runtime/releases/download/continuous/runtime-x86_64" -o "$RUNTIME"
fi
rm -f build-switch/installer/app.squashfs
mksquashfs "$APPDIR" build-switch/installer/app.squashfs -root-owned -noappend -comp gzip >/dev/null
cat "$RUNTIME" build-switch/installer/app.squashfs > dist/SwitchLink-Installer-Linux-x86_64.AppImage
chmod +x dist/SwitchLink-Installer-Linux-x86_64.AppImage

# 2. Build portable Windows (.exe) and macOS (.app) installers embedding fresh switchlink.nro
cp -f build-switch/switchlink.nro installer/switchlink.nro
if [ ! -f installer/go.mod ]; then
    (cd installer && /usr/bin/go mod init switchlink_installer)
fi

x86_64-w64-mingw32-gcc -O2 -c build-switch/installer/embedded_nro.c -o build-switch/installer/embedded_nro_win.o
x86_64-w64-mingw32-g++ -std=c++20 -O2 -Wall -Wextra -mwindows -municode \
    -static -static-libgcc -static-libstdc++ \
    installer/win_installer.cpp \
    build-switch/installer/embedded_nro_win.o \
    -lgdi32 -luser32 -lole32 -luuid -lportabledeviceguids -loleaut32 \
    -o dist/SwitchLink-Installer-Windows-x64.exe

MAC_APP="dist/SwitchLink-Installer-macOS.app"
mkdir -p "$MAC_APP/Contents/MacOS"
cat << 'PLIST' > "$MAC_APP/Contents/Info.plist"
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleExecutable</key><string>SwitchLink-Installer</string>
    <key>CFBundleIdentifier</key><string>com.ixenet.switchlink.installer</string>
    <key>CFBundleName</key><string>SwitchLink Installer</string>
    <key>CFBundlePackageType</key><string>APPL</string>
    <key>CFBundleShortVersionString</key><string>1.1.0</string>
    <key>LSMinimumSystemVersion</key><string>11.0</string>
</dict>
</plist>
PLIST
(cd installer && GOOS=darwin GOARCH=amd64 /usr/bin/go build -ldflags="-s -w" -o ../build-switch/installer/mac_amd64 cross_installer.go)
(cd installer && GOOS=darwin GOARCH=arm64 /usr/bin/go build -ldflags="-s -w" -o ../build-switch/installer/mac_arm64 cross_installer.go)
python3 - << 'MACFAT'
import struct
a = open("build-switch/installer/mac_amd64", "rb").read()
b = open("build-switch/installer/mac_arm64", "rb").read()
off_a = 4096
off_b = (off_a + len(a) + 16383) & ~16383
with open("dist/SwitchLink-Installer-macOS.app/Contents/MacOS/SwitchLink-Installer", "wb") as f:
    f.write(struct.pack(">II", 0xCAFEBABE, 2))
    f.write(struct.pack(">IIIII", 0x01000007, 0x00000003, off_a, len(a), 12))
    f.write(struct.pack(">IIIII", 0x0100000C, 0x00000000, off_b, len(b), 14))
    f.write(b"\x00" * (off_a - f.tell()))
    f.write(a)
    f.write(b"\x00" * (off_b - f.tell()))
    f.write(b)
MACFAT
chmod +x "$MAC_APP/Contents/MacOS/SwitchLink-Installer"
rm -f installer/switchlink.nro

echo "=== Built Portable Installers with latest switchlink.nro ==="
ls -lh dist/SwitchLink-Installer-Linux-x86_64.AppImage dist/SwitchLink-Installer-Windows-x64.exe "$MAC_APP/Contents/MacOS/SwitchLink-Installer"
