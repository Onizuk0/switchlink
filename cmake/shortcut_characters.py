"""Generate compact Unicode ranges instead of depending on the console locale."""
import pathlib
import sys
import unicodedata

def ranges(name, groups):
    lines = ["constexpr Range " + name + "[] = {"]
    start = None
    for cp in range(0x110000):
        # Exclude invisible fillers, variation selectors and combining grapheme joiner.
        allowed = (unicodedata.category(chr(cp))[0] in groups and
                   cp not in (0x034f, 0x115f, 0x1160, 0x3164, 0xffa0) and
                   not (0x180b <= cp <= 0x180f or 0xfe00 <= cp <= 0xfe0f or 0xe0100 <= cp <= 0xe01ef))
        if allowed and start is None:
            start = cp
        elif not allowed and start is not None:
            lines.append(f"    {{0x{start:x}, 0x{cp-1:x}}},")
            start = None
    return "\n".join(lines + ["};", ""])

out = pathlib.Path(sys.argv[1]) / "shortcut_characters.inc"
data = ranges("title_letters", "LN") + ranges("title_marks", "M")
if not out.exists() or out.read_text() != data:
    out.write_text(data)
