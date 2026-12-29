#!/usr/bin/env python3
import os, shutil, struct, subprocess, sys

root = sys.argv[1]
bdir = sys.argv[2]
romfs = os.path.join(bdir, "romfs")
icon_jpg = os.path.join(bdir, "icon_256.jpg")
script_mtime = os.path.getmtime(os.path.abspath(__file__))

def needs_update(src, dst):
    if not os.path.exists(dst):
        return True
    dst_mtime = os.path.getmtime(dst)
    return os.path.getmtime(src) > dst_mtime or script_mtime > dst_mtime

def png_to_rgba(src, dst, size, resize=True):
    if not needs_update(src, dst):
        return
    geometry = ["-filter", "Mitchell", "-resize", f"{size}x{size}!"] if resize else []
    raw = subprocess.check_output([
        "magick", src, "-background", "none",
        *geometry, "-depth", "8", "rgba:-"
    ])
    if len(raw) != size * size * 4:
        raise ValueError(f"{src}: expected {size}x{size} RGBA")
    with open(dst, "wb") as f:
        f.write(struct.pack("<II", size, size))
        f.write(raw)

for cat, sz in [("buttons", 64), ("icons", 256), ("flags", 256)]:
    src_d = os.path.join(root, "assets", cat)
    dst_d = os.path.join(romfs, cat)
    os.makedirs(dst_d, exist_ok=True)
    for fn in sorted(os.listdir(src_d)):
        if fn.endswith("_512x512.png"):
            name = fn[:-len("_512x512.png")]
            png_to_rgba(os.path.join(src_d, fn), os.path.join(dst_d, f"{name}.rgba"), sz)

os.makedirs(os.path.join(romfs, "qr"), exist_ok=True)
# Native 8 px modules with a four-module quiet zone on every side.
for name in ("tg", "github_issues"):
    png_to_rgba(os.path.join(root, "assets", "qr", f"{name}_qr.png"),
                os.path.join(romfs, "qr", f"{name}.rgba"), 328, resize=False)

bg_src = os.path.join(root, "assets", "bg_1920x1080.jpg")
bg_dst = os.path.join(romfs, "bg.jpg")
if needs_update(bg_src, bg_dst):
    shutil.copyfile(bg_src, bg_dst)

ico_src = os.path.join(root, "assets", "ico_512x512.png")
png_to_rgba(ico_src, os.path.join(romfs, "icons", "app_logo.rgba"), 256)
if needs_update(ico_src, icon_jpg):
    subprocess.check_call([
        "magick", ico_src, "-background", "#0a101c", "-alpha", "remove", "-alpha", "off",
        "-resize", "256x256!", "-colorspace", "sRGB", "-type", "TrueColor",
        "-define", "jpeg:color-space=RGB", "-strip", "-interlace", "none",
        "-sampling-factor", "2x2", "-quality", "92", icon_jpg
    ])

# Keep the transparent badge separate from the opaque application artwork.
png_to_rgba(os.path.join(root, "assets", "ico_64x64_nobg.png"),
            os.path.join(romfs, "shortcut_badge.rgba"), 64)
