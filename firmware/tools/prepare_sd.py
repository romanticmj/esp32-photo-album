# /// script
# requires-python = ">=3.10"
# dependencies = ["pillow>=10"]
# ///
"""Prepare an SD-card folder. Dates normally come from sequence_name_YYYY-MM-DD.jpg."""
import argparse
import datetime as dt
import json
import re
import shutil
from pathlib import Path
from PIL import Image

def capture_date(name):
    match=re.search(r'_(\d{4}-\d{2}-\d{2})\.(?:jpg|jpeg)$',name,re.I)
    if not match:
        return None
    return dt.date.fromisoformat(match.group(1)).isoformat()

def prepare(input_dir, output_dir, manifest=None, size=(800,480), max_bytes=3*1024*1024):
    if output_dir.exists():
        raise ValueError(f'Output already exists: {output_dir}; choose a new output directory')
    dates={}
    if manifest:
        data=json.loads(manifest.read_text())
        entries=data if isinstance(data,list) else data.get('photos',[])
        for row in entries:
            name=row.get('final_name') or row.get('file')
            raw=row.get('shot_date') or row.get('date')
            if name and raw:
                dates[name]=dt.date.fromisoformat(raw.replace('.','-')).isoformat()
    files=sorted(p for p in input_dir.iterdir() if p.is_file() and p.suffix.lower() in ('.jpg','.jpeg'))
    if not files or len(files)>2000:
        raise ValueError('Expected 1–2000 JPG files')
    rows=[]
    for photo in files:
        with Image.open(photo) as im:
            if im.format!='JPEG' or im.size!=size:
                raise ValueError(f'{photo.name}: expected actual JPEG, {size[0]}x{size[1]}')
            im.verify()
        if photo.stat().st_size>max_bytes:
            raise ValueError(f'{photo.name}: JPEG must be <={max_bytes//1048576} MiB')
        date=capture_date(photo.name) or dates.get(photo.name)
        if not date:
            raise ValueError(f'{photo.name}: no capture date; use a filename with _YYYY-MM-DD.jpg or --manifest')
        rows.append({'file':photo.name,'date':date})
    (output_dir/'PIC').mkdir(parents=True)
    for photo in files:
        shutil.copy2(photo,output_dir/'PIC'/photo.name)
    (output_dir/'photos.json').write_text(json.dumps({'version':1,'photos':rows},ensure_ascii=False,indent=2)+'\n')
    return rows

if __name__=='__main__':
    p=argparse.ArgumentParser(); p.add_argument('--input',type=Path,required=True); p.add_argument('--output',type=Path,required=True); p.add_argument('--manifest',type=Path);p.add_argument('--profile',choices=['photopainter','e6_4in','e6_13in3'],default='photopainter')
    args=p.parse_args()
    profile=json.loads((Path(__file__).resolve().parents[1]/'variants'/args.profile/'profile.json').read_text());rows=prepare(args.input,args.output,args.manifest,(profile['width'],profile['height']),profile['max_jpeg_bytes'])
    print(f'Prepared {len(rows)} photos. Copy PIC/ and photos.json to the SD card root.')
