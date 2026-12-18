#!/usr/bin/env python3
"""Exercise the artifacts without changing the host's packages or actual user config."""
import os,tempfile,subprocess,time,signal
from pathlib import Path
dist=Path(__file__).resolve().parents[1]/'dist'
def run(*a,ok=0):
    proc=subprocess.run(a,capture_output=True,timeout=12)
    assert proc.returncode==ok,(a,proc.returncode,proc.stderr)
    return proc.stdout
def gui(*a):
    p=subprocess.Popen(a,stdout=subprocess.PIPE,stderr=subprocess.PIPE,env={**os.environ,'QT_QPA_PLATFORM':'offscreen'})
    time.sleep(1.3)
    if p.poll() is None:p.send_signal(signal.SIGINT)
    stdout,stderr=p.communicate(timeout=9)
    assert p.returncode==0 and b'Traceback' not in stderr,(a,stderr,p.returncode)
def cli(*a):
    assert b'DialMix 4.2' in run(*a,'version')
    assert run(*a,'language','ru').strip()==b'ru'
    assert b'Language' not in run(*a,'help') and 'язык' in run(*a,'help').decode().lower()
    assert run(*a,'--lang','en','language').strip()==b'en'
    assert run(*a,'language').strip()==b'ru'
    assert run(*a,'language','en').strip()==b'en' and b'language' in run(*a,'help')
    run(*a,'step','7')
    assert b'step=7' in run(*a,'pause')
    run(*a,'step','0',ok=2)
    run(*a,'start')
    run(*a,'stop')
    time.sleep(.45)
with tempfile.TemporaryDirectory() as temp:
    tmp=Path(temp);os.chdir(tmp)
    for k in ('HOME','XDG_CONFIG_HOME','XDG_RUNTIME_DIR','XDG_DATA_HOME'):os.environ[k]=str(tmp/k)
    Path(os.environ['HOME']).mkdir();os.environ.pop('DISPLAY',None);os.environ.pop('WAYLAND_DISPLAY',None)
    for file in dist.glob('*4.2*.tar.gz'):run('tar','-xzf',file)
    from zipfile import ZipFile
    def legal(base):
        for name in ('LICENSE','THIRD_PARTY_NOTICES.md'):
            assert (base/name).read_bytes()==(dist.parent/name).read_bytes()
    for file in dist.glob('*4.2*.zip'):
        run('unzip','-tq',file)
        if 'Windows' in file.name:
            with ZipFile(file) as z:
                for name in ('LICENSE','THIRD_PARTY_NOTICES.md'):
                    assert z.read(name)==(dist.parent/name).read_bytes()
                for item in z.namelist():
                    if item.endswith('.exe'):assert z.read('LICENSE') in z.read(item)
    def check_pe(data, name):
        for text in (name, 'Copyright (c) 2026 narukami', 'SPDX-License-Identifier: MIT'):
            assert (text + '\0').encode('utf-16le') in data, text
        for notice in ('LICENSE','THIRD_PARTY_NOTICES.md'):
            assert (dist.parent/notice).read_bytes() in data
    if (dist/'DialMix-4.2-Setup-x64.exe').exists():
        check_pe((dist/'DialMix-4.2-Setup-x64.exe').read_bytes(), 'DialMix Setup')
        with ZipFile(dist/'DialMix-4.2-Windows-x64.zip') as archive:
            check_pe(archive.read('DialMix.exe'), 'DialMix.exe')
            check_pe(archive.read('console/dialmix.exe'), 'DialMix Console')
    legal(tmp/'DialMix-4.2')
    legal(tmp/'DialMix-console-4.2')
    full=tmp/'DialMix-4.2'
    cli(full/'dialmix')
    gui(full/'dialmix-gui')
    cli(tmp/'DialMix-console-4.2/dialmix')
    print('Archives OK',flush=True)
    for _ in range(2):run('/usr/bin/python3',full/'install.py')
    prefix=Path.home()/'.local'
    cli(prefix/'bin/dialmix');gui(prefix/'bin/dialmix-gui')
    run('/usr/bin/python3',prefix/'lib/dialmix/install.py','--remove')
    assert not (prefix/'lib/dialmix').exists() and not (prefix/'bin/dialmix').is_symlink()
    assert (Path(os.environ['XDG_CONFIG_HOME'])/'dialmix/state.json').exists()
    print('User install, upgrade and removal OK',flush=True)
    run('dpkg-deb','-x',next(dist.glob('*4.2*.deb')),tmp/'deb')
    legal(tmp/'deb/usr/lib/dialmix')
    cli(tmp/'deb/usr/bin/dialmix');gui(tmp/'deb/usr/bin/dialmix-gui')
    print('DEB extraction, CLI, GUI OK',flush=True)
    image=next(dist.glob('*4.2*.AppImage'))
    cli(image,'--terminal');gui(image)
    if image.read_bytes()[8:11]==b'AI\x01':
        assert image.read_bytes()[32769:32774]==b'CD001'
        run(image,'--appimage-extract')
        for f in (tmp/'deb/usr/lib/dialmix').rglob('*'):
            if f.is_file() and '__pycache__' not in f.parts:
                assert f.read_bytes()==(tmp/'squashfs-root'/f.relative_to(tmp/'deb')).read_bytes()
        cli(tmp/'squashfs-root/AppRun','--terminal')
    print('AppImage CLI, background listener, GUI, extraction OK',flush=True)
