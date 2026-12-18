"""Assemble the public release from a tested dist directory or CI artifacts."""
from pathlib import Path
import argparse
import hashlib
import json
import re
import shutil
import zipfile

root=Path(__file__).resolve().parents[1]
version=json.loads((root/'codemeta.json').read_text(encoding='utf-8'))['version']
short=version.removesuffix('.0') if version.count('.')==2 else version
prefix='DialMix-'+short
required=[
    prefix+'-Setup-x64.exe',prefix+'-Windows-x64.zip',prefix+'-Console-Windows-x64.zip',
    prefix+'-Linux-x86_64.tar.gz',prefix+'-Console-Linux-x86_64.tar.gz',
    prefix+'-x86_64.AppImage','dialmix_'+short+'-1_amd64.deb',prefix+'-Source.zip'
]
rpm='dialmix-'+short+'-1.x86_64.rpm'
def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('source',type=Path)
    parser.add_argument('output',type=Path)
    parser.add_argument('--tag')
    parser.add_argument('--require-rpm',action='store_true')
    args=parser.parse_args()
    if args.tag and (not re.fullmatch(r'v\d+\.\d+\.\d+',args.tag) or args.tag!='v'+version):
        parser.error('Tag must match v'+version)
    src=args.source
    out=args.output
    names=required+([rpm] if args.require_rpm or (src/rpm).exists() else [])
    missing=[name for name in names if not (src/name).is_file() or (src/name).is_symlink()]
    if missing:parser.error('Missing artifacts '+str(missing))
    if out.exists() and any(out.iterdir()):parser.error('Use an empty output directory')
    out.mkdir(parents=True,exist_ok=True)
    for name in names:
        if name.endswith('.zip'):
            with zipfile.ZipFile(src/name) as z:
                if z.testzip():raise ValueError(name)
        shutil.copyfile(src/name,out/name)
    (out/(prefix+'-x86_64.AppImage')).chmod(0o755)
    for name in ('LICENSE','THIRD_PARTY_NOTICES.md'):shutil.copyfile(root/name,out/name)
    for code in ('en','ru'):
        shutil.copyfile(root/'docs/releases'/(short+'.'+code+'.md'),out/('RELEASE.'+code+'.md'))
    sums=''.join(hashlib.sha256(f.read_bytes()).hexdigest()+'  '+f.name+'\n' for f in sorted(out.iterdir()))
    (out/'SHA256SUMS.txt').write_text(sums,encoding='ascii',newline='\n')
    print('Release',version,'ready in',out)
if __name__=='__main__':main()
