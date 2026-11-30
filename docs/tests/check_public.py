"""Validate GitHub local links, example images, and absence of known private credentials."""
import argparse,json,re,zipfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
p=argparse.ArgumentParser();p.add_argument('--private-config',type=Path);p.add_argument('--archive',type=Path);args=p.parse_args()
ignored={'.pio','.git','.installer-venv','.build-venv','__pycache__','release'}
files=[f for f in ROOT.rglob('*') if f.is_file() and not any(part in ignored for part in f.relative_to(ROOT).parts)]
missing=[]
for file in files:
 if file.suffix!='.md':continue
 for target in re.findall(r'!?\[[^\]]*\]\(([^\s)]+)\)|(?:src|href)="([^"]+)"',file.read_text()):
  link=next(v for v in target if v);link=link.split('#')[0]
  if not link or '://' in link or link.startswith('mailto:'):continue
  if not (file.parent/link).exists():missing.append(str(file.relative_to(ROOT))+': '+link)
assert not missing,'Broken local links: '+str(missing)
rows=json.loads((ROOT/'docs/assets/examples.json').read_text());assert len(rows)==18
assert {r['size'] for r in rows}=={'600x400','800x480','1600x1200'}
assert all(r['subject_retained'] and not r['shot_date'] for r in rows)
assert all((ROOT/r['file']).exists() and (ROOT/r['preview']).exists() for r in rows)
for file in files:
 assert file.name not in ('wifi_private.h','frame-config.json'),'Private config filename in public tree'
 if file.suffix=='.json' and file.name.endswith('example.json'):
  data=json.loads(file.read_text());assert not any(data.get(k) for k in ('wifi_password','webdav_password','setup_password'))
if args.private_config:
 private=json.loads(args.private_config.read_text())
 secrets=[str(private[k]).encode() for k in ('wifi_password','webdav_password','webdav_username','webdav_url') if private.get(k)]
 for file in files:
  content=file.read_bytes();assert all(value not in content for value in secrets),'Known private credential found in '+str(file.relative_to(ROOT))
 if args.archive:
  with zipfile.ZipFile(args.archive) as z:
   assert z.testzip() is None
   for name in z.namelist():assert all(value not in z.read(name) for value in secrets),'Private credential in release archive'
print(f'PASS: {len(files)} public files, GitHub local links, 18 retained-subject examples, blank config template'+(', known credentials absent from source and archive' if args.private_config else ''))
