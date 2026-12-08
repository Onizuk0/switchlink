#!/usr/bin/env python3
import os, shutil, struct, subprocess, sys

root = sys.argv[1]
bdir = sys.argv[2]
romfs = os.path.join(bdir, "romfs")
icon_jpg = os.path.join(bdir, "icon_256.jpg")

if os.path.exists(icon_jpg) and os.path.exists(os.path.join(romfs, "icons", "desktop.rgba")):
    sys.exit(0)

def png_to_rgba(src, dst, size):
    raw = subprocess.check_output([
        "magick", src, "-background", "none", "-resize", f"{size}x{size}!", "-depth", "8", "rgba:-"
    ])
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

shutil.copyfile(os.path.join(root, "assets", "bg_1920x1080.jpg"), os.path.join(romfs, "bg.jpg"))
ico_src = os.path.join(root, "assets", "ico_512x512.png")
png_to_rgba(ico_src, os.path.join(romfs, "icons", "app_logo.rgba"), 256)
subprocess.check_call([
    "magick", ico_src, "-background", "#0a101c", "-alpha", "remove", "-alpha", "off",
    "-resize", "256x256!", "-colorspace", "sRGB", "-type", "TrueColor",
    "-define", "jpeg:color-space=RGB", "-strip", "-interlace", "none",
    "-sampling-factor", "2x2", "-quality", "92", icon_jpg
])
