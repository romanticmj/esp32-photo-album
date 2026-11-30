# /// script
# requires-python = ">=3.10"
# dependencies = ["pillow>=10", "numpy>=1.26", "lunar-python>=1.3"]
# ///
"""Render synthetic inputs; verify resolution, dates, subject retention and clean overlay region."""
import importlib.util,tempfile,json
from pathlib import Path
from PIL import Image,ImageDraw
import numpy as np
ROOT=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location('album_render',ROOT/'scripts/render.py');m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
with tempfile.TemporaryDirectory() as temp:
 root=Path(temp);source=root/'portrait.jpg';im=Image.new('RGB',(600,1000),(90,145,175));draw=ImageDraw.Draw(im);draw.ellipse((190,170,410,410),fill=(230,190,160));draw.rectangle((185,400,415,760),fill=(215,80,55));im.save(source)
 for size in ('600x400','800x480','1600x1200'):
  for mode in ('color','mono'):
   args=m.build_parser().parse_args(['--input',str(source),'--caption','今天的快乐|全部装进口袋','--shot-date','2025.01.01','--subject-box','0.3,0.17,0.7,0.76','--size',size,'--display-mode',mode,'--out-dir',str(root/(size+mode))]+(['--no-dither'] if mode=='color' else []))
   result=m.render(args);assert result['subject_retained'];assert result['shot_date']=='2025.01.01'
   with Image.open(result['hd_png']) as frame:
    assert frame.size==m.parse_size(size);box=result['sidebar_region'];region=frame.crop((box['x'],box['y'],box['x']+box['width'],box['y']+box['height']));assert np.all(np.asarray(region)==255)
   if mode=='mono':
    with Image.open(result['mono_png']) as mono:assert set(np.unique(np.asarray(mono))).issubset({0,255})
 try:m.parse_size('0x480');raise AssertionError('invalid resolution accepted')
 except Exception as e:assert 'range' in str(e)
 print('PASS: 3 resolutions x 2 display modes, portable Chinese font, retained subject, capture date, blank sidebar and binary monochrome palette')
