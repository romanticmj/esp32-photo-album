# /// script
# requires-python = ">=3.10"
# dependencies = ["pillow>=10"]
# ///
"""Compose 800x480 documentation previews using the firmware's own sidebar renderer."""
import argparse
from pathlib import Path
from PIL import Image,ImageOps,ImageDraw,ImageFont
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--sidebar',type=Path,required=True);args=p.parse_args();sidebar=Image.open(args.sidebar).convert('RGB')
assert sidebar.size==(800,480)
box=(557,16,790,464)
assets=ROOT/'docs/assets'
for name in ('sunglasses','playtime','bear-suit'):
 frame=Image.open(assets/'examples/800x480/color'/f'{name}.jpg').convert('RGB');frame.paste(sidebar.crop(box),box);frame.save(assets/f'device-preview-{name}.png')
 if name=='bear-suit':frame.save(assets/'hero.png')
print('Created 3 firmware sidebar composites (demo date/weather).')
