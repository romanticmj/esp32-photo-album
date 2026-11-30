#!/usr/bin/env python3
"""Guided ESP32 photo album installation; Python 3.10+, no global Git configuration changes."""
import argparse,importlib.util,json,os,shutil,subprocess,sys,tempfile,urllib.request,zipfile,stat,datetime
from pathlib import Path
PROFILES=['photopainter','e6_4in','e6_13in3']
REPOSITORY='https://github.com/romanticmj/esp32-photo-album'
def bootstrap():
 root=Path(__file__).resolve().parent
 if (root/'firmware/variants/photopainter/profile.json').is_file():return root
 cache=Path.home()/'.cache/esp32-photo-album'
 print('Downloading public source and firmware from '+REPOSITORY)
 with tempfile.TemporaryDirectory() as t:
  archive=Path(t)/'source.zip'
  with urllib.request.urlopen('https://codeload.github.com/romanticmj/esp32-photo-album/zip/refs/heads/main',timeout=30) as response,archive.open('wb') as file:shutil.copyfileobj(response,file)
  staging=Path(t)/'source';staging.mkdir()
  with zipfile.ZipFile(archive) as z:
   if sum(i.file_size for i in z.infolist())>250*1024*1024:raise RuntimeError('Archive exceeds size limit')
   for info in z.infolist():
    destination=(staging/info.filename).resolve()
    if not destination.is_relative_to(staging.resolve()) or stat.S_ISLNK(info.external_attr>>16):raise RuntimeError('Invalid archive path')
   z.extractall(staging)
  candidates=list(staging.glob('*/firmware/variants/photopainter/profile.json'))
  if len(candidates)!=1:raise RuntimeError('Downloaded project structure is invalid')
  source=candidates[0].parents[3]
  # Replace only the download cache. Personal configuration must stay outside it.
  cache.mkdir(parents=True,exist_ok=True)
  destination=Path(tempfile.mkdtemp(prefix='source-',dir=cache))
  shutil.copytree(source,destination,dirs_exist_ok=True)
 return destination

def yes(prompt,default=False):
 value=input(prompt+(' [Y/n]: ' if default else ' [y/N]: ')).strip().lower()
 return value in ('y','yes','是') or (not value and default)
def choose_profile(value):
 if value:return value
 print('1. PhotoPainter 7.3-inch E6 800x480 (default)\n2. ESP32-S3 N16R8 + 4-inch E6 600x400\n3. ESP32-S3 N16R8 + 13.3-inch E6 1600x1200')
 result=input('Choose hardware [1]: ').strip() or '1'
 if result not in ('1','2','3'):raise RuntimeError('Choose 1, 2, or 3')
 return PROFILES[int(result)-1]
def install_skills(root,directory,replace=False):
 directory=directory.expanduser();directory.mkdir(parents=True,exist_ok=True)
 for name in ('baby-photo-frame','esp32-photo-album-install'):
  source=root/'skills'/name;destination=directory/name
  if destination.exists():
   if not replace:print('Existing skill retained: '+name);continue
   backup=directory/(name+'.backup-'+datetime.datetime.now().strftime('%Y%m%d%H%M%S'));shutil.move(destination,backup)
  shutil.copytree(source,destination)
 print('Skills installed in '+str(directory))
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--profile',choices=PROFILES);p.add_argument('--port');p.add_argument('--config',type=Path);p.add_argument('--factory',action='store_true');p.add_argument('--yes',action='store_true');p.add_argument('--dry-run',action='store_true');p.add_argument('--install-skills',action='store_true');p.add_argument('--skills-only',action='store_true');p.add_argument('--skills-dir',type=Path,default=Path.home()/'.agents/skills');p.add_argument('--replace-skills',action='store_true')
 args=p.parse_args()
 if (args.yes or not sys.stdin.isatty()) and not args.profile and not args.skills_only:p.error('Noninteractive installation requires --profile')
 if args.config and not args.config.expanduser().is_file():raise RuntimeError('Private configuration file not found')
 root=bootstrap()
 if args.config and args.config.expanduser().resolve().is_relative_to(root.resolve()):raise RuntimeError("Private config must stay outside the public project")
 if args.skills_only:
  if args.dry_run:print('Plan: install two skills in '+str(args.skills_dir));return
  install_skills(root,args.skills_dir,args.replace_skills);return
 profile=choose_profile(args.profile);metadata=json.loads((root/'firmware/variants'/profile/'profile.json').read_text())
 print('\nStep 1/4: Hardware\n'+metadata['board']+' / '+str(metadata['width'])+'x'+str(metadata['height']))
 print('Wiring guide: '+str(root/'firmware/variants'/profile/'README.md'))
 print('Flash: 16MB; PSRAM: 8MB OPI; only this named board/module is supported. USB detection cannot identify the connected screen.')
 if args.dry_run:
  print('Plan: checksum-verify '+profile+' binaries; select USB port; '+('erase flash then ' if args.factory else '')+'flash; '+('import external private configuration' if args.config else 'pair using screen hotspot instructions'))
  return
 if not args.yes and not yes('Does your hardware match this profile and wiring?'):raise RuntimeError('Installation cancelled before flashing')
 if args.factory and not args.yes and not yes('Factory mode erases onboard settings and playback progress. Continue?'):raise RuntimeError('Factory erase cancelled')
 spec=importlib.util.spec_from_file_location('album_flash',root/'firmware/tools/flash.py');flash=importlib.util.module_from_spec(spec);spec.loader.exec_module(flash)
 print('\nStep 2/4: Isolated flashing tools and USB connection')
 python=flash.tool_python();port=args.port
 if not port:
  try:port=flash.device_port(python)
  except RuntimeError as error:
   if args.yes or not sys.stdin.isatty():raise
   print(error);port=input('Enter the serial port (COMx or /dev/...): ').strip()
  if not port:raise RuntimeError('A serial port is required')
 print('\nStep 3/4: Verify and install '+profile+' on '+port)
 command=[str(python),str(root/'firmware/tools/flash.py'),'--profile',profile,'--port',port]
 if args.factory:command.append('--factory')
 if args.config:command+=['--config',str(args.config.expanduser().resolve())]
 subprocess.run(command,check=True)
 print('\nStep 4/4: Pairing and photos\nOn your phone, connect to the PhotoAlbum hotspot and password shown on screen. Open http://192.168.4.1 and save home Wi-Fi settings.')
 print('Place '+str(metadata['width'])+'x'+str(metadata['height'])+' JPGs in TF /PIC; max '+str(metadata['max_jpeg_bytes']//1048576)+' MiB. Short KEY: next; hold KEY 3s: settings.')
 print('For external modules: FAT32 TF socket needs 3.3V supply and 10k CMD/D0 pull-ups; optional PCF85063/SHTC3 use the documented I2C pins.')
 want=args.install_skills or (not args.yes and sys.stdin.isatty() and yes('Install photo rendering and guided setup skills?',True))
 if want:install_skills(root,args.skills_dir,args.replace_skills)
 print('Finished. Keep private configuration outside the project and download cache.')
if __name__=='__main__':
 try:main()
 except (RuntimeError,OSError,subprocess.CalledProcessError,ValueError,EOFError) as e:print('Installation stopped: '+str(e),file=sys.stderr);sys.exit(1)
