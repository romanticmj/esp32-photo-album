# /// script
# requires-python = ">=3.10"
# dependencies = ["pillow>=10", "numpy>=1.26", "lunar-python>=1.3"]
# ///
"""Rebuild public README examples from attributed source photos; never invent capture dates."""
import importlib.util,json
from pathlib import Path
from PIL import Image
ROOT=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location('render',ROOT/'skills/baby-photo-frame/scripts/render.py');m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
assets=ROOT/'docs/assets';rows=json.loads((assets/'sources.json').read_text());results=[]
for row in rows:
 for size in ('600x400','800x480','1600x1200'):
  for mode in ('color','mono'):
   source=assets/'sources'/row['file'];out=assets/'examples'/size/mode
   args=m.build_parser().parse_args(['--input',str(source),'--caption',row['caption'],'--subject-box',','.join(map(str,row['subject_box'])),'--date-unknown','--signature','公开演示样例','--size',size,'--display-mode',mode,'--brightness',str(row['brightness']),'--out-dir',str(out)])
   result=m.render(args);assert result['subject_retained']
   name=source.stem;preview=result['e6_png' if mode=='color' else 'mono_png']
   with Image.open(preview) as im:im.save(out/(name+'.png'))
   with Image.open(result['hd_png'] if mode=='color' else result['mono_png']) as im:im.convert('RGB').save(out/(name+'.jpg'),quality=95,subsampling=0)
   # Keep one standard PNG/JPG per variant, metadata and source. Avoid duplicate giant x2/BMP previews.
   for key in ('hd_png','e6_png','e6_bmp','e6_x2_png','mono_png','mono_bmp','mono_x2_png'):
    if key in result:Path(result[key]).unlink()
   result={k:v for k,v in result.items() if not k.endswith(('png','bmp'))};result.update(file=str((out/(name+'.jpg')).relative_to(ROOT)),preview=str((out/(name+'.png')).relative_to(ROOT)))
   results.append(result)
   print(size,mode,name,result['composition'])
(assets/'examples.json').write_text(json.dumps(results,ensure_ascii=False,indent=2)+'\n')
