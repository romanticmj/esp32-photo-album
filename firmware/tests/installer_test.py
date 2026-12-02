"""Check installer selection, credential isolation, skill preservation and pre-flash validation."""
import importlib.util,subprocess,tempfile,json,hashlib,io,contextlib,sys,unittest,os,threading,time,select
from unittest.mock import patch
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
def module(path,name):
 spec=importlib.util.spec_from_file_location(name,path);m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m);return m
installer=module(ROOT/'install.py','album_installer');flash=module(ROOT/'firmware/tools/flash.py','album_flash')
packager=module(ROOT/'firmware/tools/package.py','album_packager')
class InstallerTests(unittest.TestCase):
 def test_profiles_and_no_usb_dry_run(self):
  for profile in installer.PROFILES:
   result=subprocess.run([sys.executable,str(ROOT/'install.py'),'--profile',profile,'--dry-run'],capture_output=True,text=True)
   self.assertEqual(result.returncode,0,result.stderr);self.assertIn(profile,result.stdout);self.assertIn('Plan:',result.stdout)
 def test_noninteractive_requires_profile(self):
  result=subprocess.run([sys.executable,str(ROOT/'install.py'),'--yes'],capture_output=True,text=True)
  self.assertNotEqual(result.returncode,0);self.assertIn('requires --profile',result.stderr)
 def test_existing_skill_is_preserved_and_replace_backed_up(self):
  with tempfile.TemporaryDirectory() as temp:
   directory=Path(temp);(directory/'baby-photo-frame').mkdir();old=directory/'baby-photo-frame/SKILL.md';old.write_text('personal overrides')
   with contextlib.redirect_stdout(io.StringIO()):installer.install_skills(ROOT,directory)
   self.assertEqual(old.read_text(),'personal overrides')
   with contextlib.redirect_stdout(io.StringIO()):installer.install_skills(ROOT,directory,True)
   self.assertEqual(next(directory.glob('baby-photo-frame.backup-*/SKILL.md')).read_text(),'personal overrides')
 def fake_binary(self,root):
  folder=root/'variants/e6_4in/bin';folder.mkdir(parents=True)
  checksums={}
  for name in ('bootloader.bin','partitions.bin','firmware.bin'):
   data=b'fixture '+name.encode();(folder/name).write_bytes(data);checksums[name]=hashlib.sha256(data).hexdigest()
  (folder/'checksums.json').write_text(json.dumps(checksums));return folder
 def test_checksum_failure_stops_before_usb(self):
  with tempfile.TemporaryDirectory() as temp:
   root=Path(temp);binary=self.fake_binary(root);(binary/'firmware.bin').write_bytes(b'corruption')
   with patch.object(flash,'ROOT',root),patch.object(sys,'argv',['flash.py','--profile','e6_4in','--dry-run']),patch.object(flash,'tool_python') as tool:
    with self.assertRaisesRegex(RuntimeError,'checksum'):flash.main()
    tool.assert_not_called()
 def test_wrong_flash_size_stops_before_write(self):
  with tempfile.TemporaryDirectory() as temp:
   root=Path(temp);self.fake_binary(root)
   python=Path(sys.prefix)/'bin/python'
   with patch.object(flash,'ROOT',root),patch.object(sys,'argv',['flash.py','--profile','e6_4in','--port','fixture']),patch.object(flash,'tool_python',return_value=python),patch.object(flash.subprocess,'run',return_value=subprocess.CompletedProcess([],0,'Detected flash size: 8MB','')) as run:
    with self.assertRaisesRegex(RuntimeError,'16MB'):flash.main()
    self.assertEqual(run.call_count,1)
 def test_model_specific_write_command(self):
  with tempfile.TemporaryDirectory() as temp:
   root=Path(temp);self.fake_binary(root);python=Path(sys.prefix)/'bin/python'
   with patch.object(flash,'ROOT',root),patch.object(sys,'argv',['flash.py','--profile','e6_4in','--port','fixture']),patch.object(flash,'tool_python',return_value=python),patch.object(flash.subprocess,'run',return_value=subprocess.CompletedProcess([],0,'Detected flash size: 16MB','')) as run,contextlib.redirect_stdout(io.StringIO()):
    flash.main()
   command=run.call_args.args[0];self.assertIn('write-flash',command);self.assertTrue(any('variants/e6_4in/bin/firmware.bin' in x for x in command));self.assertNotIn('erase-flash',command)
   self.assertEqual(command[command.index('--flash-mode')+1],'dio')
class ReleaseTests(unittest.TestCase):
 def test_merged_image_keeps_dio_and_flash_addresses(self):
  with tempfile.TemporaryDirectory() as temp:
   root=Path(temp);boot=bytes([0xE9,3,2,0x4F])+b'bootloader';parts=b'partitions';app=b'application'
   for name,data in [('bootloader.bin',boot),('partitions.bin',parts),('firmware.bin',app)]: (root/name).write_bytes(data)
   image=packager.merged_flash(root)
   self.assertEqual(image[:len(boot)],boot)
   self.assertEqual(image[len(boot):0x8000],b'\xff'*(0x8000-len(boot)))
   self.assertEqual(image[0x8000:0x8000+len(parts)],parts)
   self.assertEqual(image[0x20000:],app)
   (root/'bootloader.bin').write_bytes(bytes([0xE9,3,0,0x4F])+b'bootloader')
   with self.assertRaisesRegex(RuntimeError,'DIO'):packager.merged_flash(root)
   (root/'bootloader.bin').write_bytes(boot+b'\xff'*0x8000)
   with self.assertRaisesRegex(RuntimeError,'Overlapping'):packager.merged_flash(root)

 @unittest.skipUnless(os.name=='posix','Requires a POSIX pseudoterminal')
 def test_mac_config_import_preserves_utf8_and_does_not_echo_credentials(self):
  self.config_exchange(b'FRAME_CONFIG_OK\n',False)

 @unittest.skipUnless(os.name=='posix','Requires a POSIX pseudoterminal')
 def test_config_rejection_is_reported_immediately(self):
  self.config_exchange(b'FRAME_CONFIG_ERROR\n',True)

 def config_exchange(self,response,rejected):
  import pty
  master,slave=pty.openpty();port=os.ttyname(slave);received=[];errors=[]
  config={'wifi_ssid':'test-network','wifi_password':'test-only','city':'测试城区'}
  def peer():
   try:
    data=b'';deadline=time.monotonic()+3
    while b'\n' not in data and time.monotonic()<deadline:
     ready,_,_=select.select([master],[],[],0.2)
     if ready:data+=os.read(master,8192)
    if b'\n' not in data:raise AssertionError('No configuration command received')
    line=data.split(b'\n',1)[0]
    if not line.startswith(b'FRAME_CONFIG '):raise AssertionError('Missing command prefix')
    received.append(json.loads(line[13:].decode('utf-8')))
    os.write(master,response[:8]);time.sleep(0.02);os.write(master,response[8:])
   except BaseException as error:
    errors.append(error)
    os.write(master,b'FRAME_CONFIG_ERROR\n')
  thread=threading.Thread(target=peer,daemon=True);thread.start();output=io.StringIO()
  try:
   with tempfile.TemporaryDirectory() as temp:
    private=Path(temp)/'config.json';private.write_text(json.dumps(config,ensure_ascii=False))
    with patch.object(flash.sys,'platform','darwin'),contextlib.redirect_stdout(output):
     if rejected:
      with self.assertRaisesRegex(RuntimeError,'rejected'):flash.provision(port,private)
     else:flash.provision(port,private)
   thread.join(timeout=3)
   self.assertFalse(thread.is_alive());self.assertFalse(errors,errors);self.assertEqual(received,[config])
   self.assertNotIn('test-only',output.getvalue())
   if not rejected:self.assertIn('imported over USB',output.getvalue())
  finally:
   os.close(master);os.close(slave)

if __name__=='__main__':unittest.main()
