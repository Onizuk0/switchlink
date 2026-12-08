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

/usr/bin/g++ -std=c++20 -O2 -Wall -Wextra \
    installer/linux_installer.cpp \
    build-switch/installer/embedded_nro.o \
    build-switch/installer/embedded_font.o \
    build-switch/installer/embedded_cjk_font.o \
    $(pkg-config --cflags --libs sdl2 SDL2_ttf) \
    -o dist/SwitchLink-Installer-Linux-x86_64.AppImage
chmod +x dist/SwitchLink-Installer-Linux-x86_64.AppImage

# 2. Build portable Windows (.exe) and macOS (.app) installers embedding fresh switchlink.nro
cp -f build-switch/switchlink.nro installer/switchlink.nro
if [ ! -f installer/go.mod ]; then
    (cd installer && /usr/bin/go mod init switchlink_installer)
fi

(cd installer && GOOS=windows GOARCH=amd64 /usr/bin/go build -ldflags="-s -w -H=windowsgui" -o ../dist/SwitchLink-Installer-Windows-x64.exe cross_installer.go)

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
    <key>CFBundleShortVersionString</key><string>1.0</string>
    <key>LSMinimumSystemVersion</key><string>11.0</string>
</dict>
</plist>
PLIST
(cd installer && GOOS=darwin GOARCH=arm64 /usr/bin/go build -ldflags="-s -w" -o "../$MAC_APP/Contents/MacOS/SwitchLink-Installer" cross_installer.go)
chmod +x "$MAC_APP/Contents/MacOS/SwitchLink-Installer"
rm -f installer/switchlink.nro

echo "=== Built Portable Installers with latest switchlink.nro ==="
ls -lh dist/SwitchLink-Installer-Linux-x86_64.AppImage dist/SwitchLink-Installer-Windows-x64.exe "$MAC_APP/Contents/MacOS/SwitchLink-Installer"
