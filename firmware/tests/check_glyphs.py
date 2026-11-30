"""Ensure every Chinese character in firmware sidebar text exists in its bitmap font."""
import re
from pathlib import Path
root=Path(__file__).resolve().parents[1]
assets=(root/'include/font_assets.h').read_text()
glyphs=re.search(r'Glyph glyphs14\[\]=\{(.*?)\};',assets).group(1)
available={int(cp) for cp in re.findall(r'\{(\d+),',glyphs)}
required=set()
for file in ('src/sidebar.cpp','include/calendar.h','include/config.h'):
    text=(root/file).read_text()
    for literal in re.findall(r'"([^"\n]*)"',text):
        required.update(ord(c) for c in literal if '\u4e00'<=c<='\u9fff')
missing=required-available
assert not missing,'Missing glyphs: '+''.join(chr(c) for c in sorted(missing))
print(f'PASS: all {len(required)} Chinese characters used by sidebar and reminders are in the font.')
