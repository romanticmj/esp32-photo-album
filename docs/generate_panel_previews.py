# /// script
# requires-python = ">=3.10"
# dependencies = ["pillow>=10"]
# ///
"""Compose three model-specific sidebar illustrations with the real firmware renderer."""
import json,subprocess,tempfile
from pathlib import Path
from PIL import Image
ROOT=Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as tmp:
 for profile,panel in [('e6_4in',4),('photopainter',73),('e6_13in3',133)]:
  meta=json.loads((ROOT/'firmware/variants'/profile/'profile.json').read_text());exe=Path(tmp)/profile;ppm=Path(tmp)/(profile+'.ppm')
  subprocess.run(['c++','-std=c++17',f'-DALBUM_PANEL={panel}','-Ifirmware/include','docs/sidebar_preview.cpp','firmware/src/graphics.cpp','firmware/src/sidebar.cpp','-o',str(exe)],cwd=ROOT,check=True)
  subprocess.run([str(exe),str(ppm)],check=True)
  side=Image.open(ppm);size=f"{meta['width']}x{meta['height']}";frame=Image.open(ROOT/'docs/assets/examples'/size/'color/bear-suit.jpg').convert('RGB');r=meta['sidebar'];box=(r['x'],r['y'],r['x']+r['width'],r['y']+r['height']);frame.paste(side.crop(box),box);frame.save(ROOT/'docs/assets'/f'device-preview-{profile}.png')
  if profile=='photopainter':frame.save(ROOT/'docs/assets/hero.png')
  print('Created model-specific demo:',profile,size)
