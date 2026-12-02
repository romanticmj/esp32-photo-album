#!/usr/bin/env python3
"""Package public sources, universal binaries and installer. No device configuration."""
import argparse,hashlib,json,shutil,zipfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
FW=ROOT/'firmware'
def merged_flash(binary):
 boot=(binary/'bootloader.bin').read_bytes()
 if len(boot)<4 or boot[0]!=0xE9 or boot[2]!=2:
  raise RuntimeError('Merged image requires the original DIO bootloader header')
 image=bytearray()
 for offset,name in ((0x0,'bootloader.bin'),(0x8000,'partitions.bin'),(0x20000,'firmware.bin')):
  if len(image)>offset:raise RuntimeError('Overlapping flash images: '+name)
  image.extend(b'\xff'*(offset-len(image)))
  image.extend((binary/name).read_bytes())
 return bytes(image)


def package(output):
 for profile in ('photopainter','e6_4in','e6_13in3'):
  binary=FW/'variants'/profile/'bin';binary.mkdir(exist_ok=True)
  for name in ('bootloader.bin','partitions.bin','firmware.bin'):
   shutil.copy2(FW/'.pio/build'/profile/name,binary/name)
  (binary/'flash-all.bin').write_bytes(merged_flash(binary))
  checksums={p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(binary.glob('*.bin'))}
  (binary/'checksums.json').write_text(json.dumps(checksums,indent=2)+'\n')
 files=[]
 for folder in ('firmware/include','firmware/src','firmware/tools','firmware/tests','firmware/licenses','firmware/web','firmware/examples','firmware/variants','skills','docs'):
  files.extend(p for p in (ROOT/folder).rglob('*') if p.is_file() and '__pycache__' not in p.parts)
 files.extend(p for p in ROOT.iterdir() if p.is_file() and p.name in ('README.md','LICENSE','NOTICE','.gitignore','install.py'))
 files.extend(FW/name for name in ('README.md','platformio.ini','partitions.csv','install.command','install.bat'))
 for file in files:
  if 'private' in file.name.lower() or file.name.startswith('frame-config.json') or file.suffix=='.pyc':raise RuntimeError('Private file blocked from release')
  if file.suffix=='.json':
   try:data=json.loads(file.read_text())
   except (ValueError,UnicodeError):continue
   def contains_credentials(value):
    if isinstance(value,dict):return any((key in ('wifi_password','webdav_password','setup_password') and bool(item)) or contains_credentials(item) for key,item in value.items())
    if isinstance(value,list):return any(contains_credentials(item) for item in value)
    return False
   if contains_credentials(data):raise RuntimeError('Nonempty credentials blocked from release')
 output=output.resolve();output.parent.mkdir(parents=True,exist_ok=True)
 if output in files:raise RuntimeError('Output overlaps input')
 with zipfile.ZipFile(output,'w',zipfile.ZIP_DEFLATED,compresslevel=9) as z:
  for p in sorted(set(files)):z.write(p,'esp32-photo-album/'+str(p.relative_to(ROOT)))
 with zipfile.ZipFile(output) as z:assert z.testzip() is None
 print('Public release:',output)
if __name__=='__main__':
 p=argparse.ArgumentParser();p.add_argument('--output',type=Path,required=True);package(p.parse_args().output)
