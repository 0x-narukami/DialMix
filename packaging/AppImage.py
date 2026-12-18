#!/usr/bin/env python3
"""Build a Type 2 AppImage with appimagetool or a Type 1 ISO with libarchive."""
from release import root,tree,dist
from pathlib import Path
import os,subprocess,tempfile,shutil,ctypes as ct,json
def iso(folder,path):
    lib=ct.CDLL('libarchive.so.13')
    p,i,q,s=ct.c_void_p,ct.c_int,ct.c_longlong,ct.c_char_p
    def call(fn,restype,argtypes,*args):
        f=getattr(lib,'archive_'+fn);f.argtypes=argtypes;f.restype=restype
        result=f(*args)
        if restype in [i,q] and result<0:raise OSError(str(fn)+' '+str(result))
        return result
    a=call('write_new',p,[])
    call('write_set_format_iso9660',i,[p],a)
    call('write_set_options',i,[p,s],a,b'iso9660:rockridge,iso9660:volume-id=DIALMIX')
    call('write_open_filename',i,[p,s],a,os.fsencode(path))
    for f in sorted(folder.rglob('*')):
        entry=call('entry_new',p,[])
        name=f.relative_to(folder).as_posix().encode()
        raw=f.read_bytes() if f.is_file() else b''
        call('entry_set_pathname',None,[p,s],entry,name)
        call('entry_set_mode',None,[p,i],entry,f.stat().st_mode)
        call('entry_set_size',None,[p,q],entry,len(raw))
        call('entry_set_mtime',None,[p,q,q],entry,int(f.stat().st_mtime),0)
        call('write_header',i,[p,p],a,entry)
        if raw:assert call('write_data',q,[p,s,q],a,raw,len(raw))==len(raw)
        call('entry_free',None,[p],entry)
    call('write_close',i,[p],a);call('write_free',i,[p],a)
def type1(stage,workspace,out):
    runtime=(root/'packaging/iso-runtime.py').read_text()
    cfile=workspace/'launch.c'
    cfile.write_text('''
#include <unistd.h>
#include <limits.h>
#include <stdlib.h>
#include <stdio.h>
int main(int argc, char **argv){
    char path[PATH_MAX+1];
    ssize_t n=readlink("/proc/self/exe",path,PATH_MAX);
    if(n<1 || n>=PATH_MAX)return 4;
    path[n]=0;
    char **args=calloc(argc+5,sizeof(char*));
    if(!args)return 4;
    args[0]="/usr/bin/python3";args[1]="-I";args[2]="-c";args[3]='''+json.dumps(runtime)+''';
    args[4]=path;
    for(int i=1;i<argc;i++)args[4+i]=argv[i];
    execv(args[0],args);
    perror(args[0]);return 4;
}
''')
    subprocess.run(['cc','-Os','-s','-o',workspace/'run',cfile],check=True)
    data=bytearray((workspace/'run').read_bytes());assert len(data)<32768 and data[:4]==b'\x7fELF'
    data[8:11]=b'AI\x01'
    iso(stage,out)
    with out.open('r+b') as file:file.write(data)
    out.chmod(0o755)
if __name__=='__main__':
    os.umask(0o022)
    with tempfile.TemporaryDirectory() as temp:
        workspace=Path(temp);stage=workspace/'DialMix.AppDir'
        tree(stage,app=True);out=dist/'DialMix-4.2-x86_64.AppImage'
        if shutil.which('appimagetool') and not os.getenv('TYPE1'):
            subprocess.run(['appimagetool',stage,out],check=True,env={**os.environ,'ARCH':'x86_64'})
        else:type1(stage,workspace,out)
