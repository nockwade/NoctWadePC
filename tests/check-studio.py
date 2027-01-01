"""Windows integration test; run in the VS developer environment after the Release build.
python -I tests/check-studio.py Original 1.25 (Qt scale factor)
"""
import os
from pathlib import Path
import re
import shutil
import sqlite3
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[1]
build = root / 'build'
os.chdir(build)
ninja = (build / 'build.ninja').read_text()
compile = ninja.split('CXX_COMPILER__NoctWadePC_unscanned_Release')[1].split('\n\n')[0]
link = ninja.split('build NoctWadePC.exe: ')[1].split('\n\n')[0]
def value(text, key):
    return re.search('  ' + key + ' = (.*)', text)[1]
flags = ' '.join(value(compile, key) for key in ('DEFINES', 'FLAGS', 'INCLUDES'))
(build / 'studio-cc.rsp').write_text(flags + ' /c ../tests/noctwade-look/studio.cpp /Fostudio-qa.obj')
objects = link.splitlines()[0].split(' |')[0].split(' ', 1)[1].replace('$:', ':')
assert '.obj' in objects and '$' not in objects
(build / 'studio-link.rsp').write_text(value(link, 'LINK_FLAGS') + ' /OUT:studio-qa.exe studio-qa.obj ' + objects + ' ' + value(link, 'LINK_LIBRARIES'))
if not os.environ.get('NW_SKIP_COMPILE'):
    subprocess.run(['cl', '/nologo', '@studio-cc.rsp'], check=True)
    subprocess.run(['link', '/nologo', '@studio-link.rsp'], check=True)
out = Path(tempfile.mkdtemp(prefix='studio-qa-', dir=build))
for name in ('NoctWadePCUpdate.exe', 'nwcore/NoctWadePCCore.exe', 'nwcore/libcronet.dll', 'nwcore/wintun.dll'):
    shutil.copy(build / name, out)
shutil.copy(build / 'studio-qa.exe', out / 'NoctWadePC.exe')
shutil.copytree(root / 'res/rule-sets', out / 'rule-sets')
(out / 'config').mkdir()
with sqlite3.connect(out / 'config/noctwade.db') as db:
    db.execute('create table settings(key text primary key,value text not null)')
    db.executemany('insert into settings values(?,?)', [('theme', sys.argv[1]), ('language', '4'),
                   ('inbound_socks_port', '30881'), ('core_dns_in_port', '30882')])
env = dict(os.environ, NW_TEST_OUT=str(out), APPDATA=str(out), LOCALAPPDATA=str(out), QT_SCALE_FACTOR=sys.argv[2], QT_SCREEN_SCALE_FACTORS="1")
print(out, flush=True)
result = subprocess.run([out / 'NoctWadePC.exe', '-appdata', str(out)], cwd=out, env=env, capture_output=True, timeout=65)
print((out / 'report.txt').read_text(encoding='utf8'))
sys.exit(result.returncode)
