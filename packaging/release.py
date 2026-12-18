#!/usr/bin/env python3
from pathlib import Path
import tempfile, sys, os, zipfile, tarfile, shutil, subprocess
root=Path(__file__).resolve().parents[1]
dist=root/'dist';dist.mkdir(exist_ok=True)
linux=root/'linux'
console=['dialmix','cli.py','core.py','desktop.py','audio.py','i18n.py','libdialmix.so']
gui=['dialmix-gui','gui.py','ui.py','style.css','dark.css','dialmix.desktop','dialmix.png']
icons=['icons/'+x.name for x in sorted((root/'src/icons').glob('*.svg'))]
legal=('LICENSE','THIRD_PARTY_NOTICES.md')
def put(source,folder,dest=None,mode=0o644):
    path=folder/(dest or source.name);path.parent.mkdir(exist_ok=True,parents=True)
    shutil.copyfile(source,path);path.chmod(mode)
def populate(folder,full=True):
    for name in legal:put(root/name,folder)
    if full:
        for text in (root/'LICENSES').glob('*.txt'):put(text,folder/'LICENSES')
    for catalog in (root/'locales').glob('*.json'):
        put(catalog,folder/'locales')
    for name in console+(gui+icons if full else []):
        put(linux/name,folder,name,0o755 if name in ('dialmix','dialmix-gui') else 0o644)
def tree(stage,app=False):
    populate(stage/'usr/lib/dialmix')
    for f in ('dialmix','dialmix-gui'):
        path=stage/'usr/bin'/f
        path.parent.mkdir(parents=True,exist_ok=True)
        if app:
            path.write_text('#!/bin/sh\nexec "$(dirname "$0")/../lib/dialmix/'+f+'" "$@"\n')
            path.chmod(0o755)
        else:path.symlink_to('../lib/dialmix/'+f)
    put(linux/'dialmix.desktop',stage/'usr/share/applications')
    put(linux/'dialmix.png',stage/'usr/share/icons/hicolor/256x256/apps')
    if app:
        put(root/'packaging/AppRun',stage,mode=0o755)
        put(linux/'dialmix.desktop',stage);put(linux/'dialmix.png',stage)
        put(linux/'dialmix.png',stage,'.DirIcon')
def deb(stage):
    tree(stage)
    put(root/'LICENSE',stage/'usr/share/doc/dialmix','copyright')
    control=stage/'DEBIAN/control';control.parent.mkdir()
    control.write_text("""Package: dialmix
Version: 4.2-1
Section: sound
Priority: optional
Architecture: amd64
Maintainer: narukami
License: MIT
Depends: python3 (>= 3.10), python3-pyqt5, python3-pyqt5.qtsvg, qttranslations5-l10n, pulseaudio-utils | pipewire-bin, pulseaudio-utils | wireplumber
Recommends: python3-gi, x11-utils, qtwayland5, qt5-image-formats-plugins, libx11-6
Description: Per-application audio control for desktop and terminal
 Adjust playback streams with a keyboard dial, Qt, CLI or TUI.
""")
    stage.chmod(0o755)
    subprocess.run(['dpkg-deb','--build','--root-owner-group','-Zxz',stage,dist/'dialmix_4.2-1_amd64.deb'],check=True)
def archive(full,stage):
    populate(stage,full)
    if full:put(root/'packaging/install.py',stage,mode=0o755)
    stage.chmod(0o755)
    def attrs(info):
        info.uid=info.gid=0;info.uname=info.gname='root'
        return info
    name='Linux' if full else 'Console-Linux'
    with tarfile.open(dist/('DialMix-4.2-'+name+'-x86_64.tar.gz'),'w:gz') as tar:
        tar.add(stage,'DialMix-4.2' if full else 'DialMix-console-4.2',filter=attrs)
def windows(native=False):
    base=root/'src' if native else root/'build'
    setup=base/('Setup.exe' if native else 'setup.exe')
    console=base/('console/dialmix.exe' if native else 'console.exe')
    put(setup,dist,'DialMix-4.2-Setup-x64.exe',0o755)
    for mode in ('Windows','Console-Windows'):
        with zipfile.ZipFile(dist/f'DialMix-4.2-{mode}-x64.zip','w',zipfile.ZIP_DEFLATED) as z:
            if mode=='Windows':
                z.write(base/'DialMix.exe','DialMix.exe')
                z.write(console,'console/dialmix.exe')
                for name in ['style.css','dark.css']:z.write(root/name,name)
            else:z.write(console,'dialmix.exe')
            for name in legal:z.write(root/name,name)
def sources():
    from repository import source_zip
    source_zip(dist/'DialMix-4.2-Source.zip')
if __name__=='__main__':
    os.umask(0o022)
    tasks=sys.argv[1:] or ['linux','windows','deb','source']
    for mode in tasks:
        if mode=='linux':
            for full in (True,False):
                with tempfile.TemporaryDirectory() as tmp:archive(full,Path(tmp))
        elif mode=='windows':windows()
        elif mode=='msvc':windows(True)
        elif mode=='deb':
            with tempfile.TemporaryDirectory() as tmp:deb(Path(tmp))
        elif mode=='source':sources()
        else:raise SystemExit('linux windows deb source')
