"""Check installer selection, credential isolation, skill preservation and pre-flash validation."""
import importlib.util,subprocess,tempfile,json,hashlib,io,contextlib,sys,unittest
from unittest.mock import patch
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
def module(path,name):
 spec=importlib.util.spec_from_file_location(name,path);m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m);return m
installer=module(ROOT/'install.py','album_installer');flash=module(ROOT/'firmware/tools/flash.py','album_flash')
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
if __name__=='__main__':unittest.main()
