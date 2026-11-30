"""Run physical mapping checks independently for every compiled panel profile."""
import subprocess,tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as tmp:
 for panel in (4,73,133):
  exe=Path(tmp)/str(panel)
  subprocess.run(['c++','-std=c++17',f'-DALBUM_PANEL={panel}','-Iinclude','tests/panel_layout_test.cpp','src/graphics.cpp','src/sidebar.cpp','-o',str(exe)],cwd=ROOT,check=True)
  subprocess.run([str(exe)],check=True)
