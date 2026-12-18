"""Embedded in the ISO system area. Read only regular files into a private directory."""
from pathlib import Path
import sys,ctypes as c,tempfile,os,signal,subprocess
exe=sys.argv[1];args=sys.argv[2:]
if args==['--appimage-version']:print('DialMix 4.2 / AppImage Type 1');sys.exit(0)
try:lib=c.CDLL('libarchive.so.13')
except OSError:sys.exit('DialMix · libarchive.so.13')
p=c.c_void_p;i=c.c_int;q=c.c_longlong;s=c.c_char_p
def call(name,ret,types,*args):
    f=getattr(lib,'archive_'+name);f.restype=ret;f.argtypes=types;result=f(*args)
    if ret in (i,q) and result<0:raise RuntimeError(name)
    return result
def extract(root):
    a=call('read_new',p,[])
    call('read_support_format_iso9660',i,[p],a)
    call('read_open_filename',i,[p,s,q],a,os.fsencode(exe),65536)
    try:
        entry=p()
        while call('read_next_header',i,[p,p],a,c.byref(entry))==0:
            name=Path(os.fsdecode(call('entry_pathname',s,[p],entry)))
            if name.is_absolute() or '..' in name.parts:sys.exit('DialMix · ISO 9660 · '+str(name))
            mode=call('entry_mode',i,[p],entry)
            if (mode&0o170000)!=0o100000:continue
            f=root/name;f.parent.mkdir(exist_ok=True,parents=True)
            with f.open('xb') as dest:call('read_data_into_fd',i,[p,i],a,dest.fileno())
            f.chmod(0o755 if mode&0o111 else 0o644)
    finally:call('read_free',i,[p],a)
if args==['--appimage-extract']:
    root=Path('squashfs-root');root.mkdir(mode=0o700);extract(root);sys.exit()
if args[:1]==['--appimage-extract-and-run']:args=args[1:]
with tempfile.TemporaryDirectory(prefix='dialmix-') as tmp:
    root=Path(tmp);extract(root)
    terminal=args[:1]==['--terminal']
    app='cli.py' if terminal else 'gui.py'
    process=subprocess.Popen([sys.executable,str(root/'usr/lib/dialmix'/app),*args[int(terminal):]],
        env={**os.environ,'APPIMAGE':exe,'APPDIR':tmp,'DIALMIX_IMAGE':exe})
    for sig in (signal.SIGINT,signal.SIGTERM,signal.SIGHUP):
        signal.signal(sig,lambda n,_:process.send_signal(n))
    sys.exit(process.wait())
