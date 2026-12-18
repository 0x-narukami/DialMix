"""List distributable sources without adding a .git folder or local build output."""
from pathlib import Path
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED

root=Path(__file__).resolve().parents[1]
patterns=(
    '.editorconfig','.gitattributes','.gitignore','.github/ISSUE_TEMPLATE/*.yml',
    '.github/workflows/*.yml','.github/PULL_REQUEST_TEMPLATE.md',
    'LICENSE','LICENSES/*.txt','*.md','codemeta.json','Makefile','style.css','dark.css',
    'assets/*.svg','docs/*.md','docs/screenshots/*.png','docs/releases/*.md',
    'src/*.c','src/*.h','src/*.rc','src/DialMix.ico','src/DialMix.manifest',
    'src/vectors.py','src/build.cmd','src/shared/*.h','src/icons/*.svg',
    'src/checks/mkstubs.py','src/checks/ui-driver.c','src/checks/ui-test.c','src/checks/test.sh',
    'build/*.py','locales/*.json','linux/*.py','linux/native.c','linux/dialmix','linux/dialmix-gui',
    'linux/dialmix.desktop','linux/dialmix.png','packaging/*.py','packaging/*.sh',
    'packaging/*.spec','packaging/AppRun','tests/*.py','tests/*.c')
excluded={'src/vectors.h','src/themes.h','src/i18n_data.h'}
def files():
    for path in sorted({p for pattern in patterns for p in root.glob(pattern)}):
        rel=path.relative_to(root).as_posix()
        if path.is_symlink() or not path.is_file():raise ValueError(rel)
        if rel not in excluded:yield rel
def source_zip(out):
    with ZipFile(out,'w',ZIP_DEFLATED) as z:
        for name in files():
            entry=ZipInfo('DialMix-4.2/'+name)
            entry.create_system=3
            executable=name.endswith('.sh') or name in ('linux/dialmix','linux/dialmix-gui','packaging/AppRun')
            entry.external_attr=(0o100755 if executable else 0o100644)<<16
            data=(root/name).read_bytes()
            if not name.endswith(('.ico','.png')):
                data=data.replace(b'\r\n',b'\n')
                if name.endswith('.cmd'):data=data.replace(b'\n',b'\r\n')
            z.writestr(entry,data,compress_type=ZIP_DEFLATED)
