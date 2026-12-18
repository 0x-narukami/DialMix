#!/usr/bin/env python3
"""Install or remove DialMix for the current desktop user."""
from pathlib import Path
import sys, os, shutil, tempfile
import json
src=Path(__file__).resolve().parent
if not (src/'i18n.py').exists():sys.path.insert(0,str(src.parent/'linux'))
import i18n
from i18n import tr
prefix=Path.home()/'.local'
share=Path(os.environ.get('XDG_DATA_HOME') or prefix/'share')
config=Path(os.environ.get('XDG_CONFIG_HOME') or Path.home()/'.config')
if not (share.is_absolute() and config.is_absolute()):sys.exit(tr('install_xdg'))
try:
    state=json.loads((config/'dialmix'/'state.json').read_text(encoding='utf-8'))
    if isinstance(state,dict):i18n.activate(state.get('language','ru'))
except (OSError,ValueError,RecursionError):pass
dst=prefix/'lib/dialmix'
menu=share/'applications/dialmix.desktop'
icon=share/'icons/hicolor/256x256/apps/dialmix.png'
auto=config/'autostart/dialmix.desktop'
links=[prefix/'bin'/n for n in ('dialmix','dialmix-gui')]
marker=dst/'.dialmix-installed'
def own(link):
    return link.is_symlink() and os.readlink(link)==str(dst/link.name)
def remove():
    if not marker.is_file() or dst.is_symlink():sys.exit(tr('install_missing'))
    for link in links:
        if own(link):link.unlink()
    if auto.is_file() and str(dst) in auto.read_text():auto.unlink()
    if menu.is_file() and str(dst) in menu.read_text():menu.unlink()
    if icon.is_file() and icon.read_bytes()==(dst/'dialmix.png').read_bytes():icon.unlink()
    shutil.rmtree(dst)
    print(tr('removed'))
def install():
    if dst.is_symlink() or (dst.exists() and not marker.exists()):sys.exit(tr('folder_taken')+' '+str(dst))
    if src==dst:sys.exit(tr('install_from_archive'))
    for f in links:
        if (f.exists() or f.is_symlink()) and not own(f):sys.exit(tr('file_taken')+' '+str(f))
    for f in (icon,menu):
        if f.is_symlink() or (f.exists() and not marker.exists()):sys.exit(tr('file_taken')+' '+str(f))
    for f in (*links,menu,icon,dst):f.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(dir=dst.parent) as tmp:
        staged=Path(tmp)/'dialmix'
        shutil.copytree(src,staged,ignore=shutil.ignore_patterns('__pycache__','*.pyc'))
        (staged/'.dialmix-installed').touch()
        previous=Path(tmp)/'previous'
        if dst.exists():dst.rename(previous)
        try:staged.rename(dst)
        except OSError:
            if previous.exists():previous.rename(dst)
            raise
    for link in links:
        if not own(link):link.symlink_to(dst/link.name)
    exe=str(dst/'dialmix-gui').replace('\\','\\\\\\\\').replace('"','\\\\"').replace('%','%%').replace('$','\\\\$').replace(chr(96),'\\\\'+chr(96))
    menu.write_text((dst/'dialmix.desktop').read_text().replace('Exec=dialmix-gui','Exec="'+exe+'"'))
    shutil.copyfile(dst/'dialmix.png',icon)
    print(tr('installed'),links[1])
    print(tr('terminal'),links[0])
if __name__=='__main__':
    if sys.argv[1:]==['--remove']:remove()
    elif not sys.argv[1:]:install()
    else:sys.exit('install.py [--remove]')
