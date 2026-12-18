from package import apis,root,src
import re,subprocess,sys
exe='console' if 'console' in sys.argv else 'setup' if 'setup' in sys.argv else 'DialMix'
dlls=apis(exe=='console')
import struct,xml.etree.ElementTree as ET
def read(*cmd):return subprocess.check_output(cmd,text=True)
def obj(opt,f):return read('objdump',opt,str(root/f))
subprocess.run(['gcc','-c',root/f'{exe}.s','-o',root/'compare.elf'],check=True)
file=root/f'{exe}.exe'
data=file.read_bytes()
sections={}
for name,size,va,ofs in re.findall(r'^\s*\d+\s+(\S+)\s+(\w+)\s+(\w+)\s+\w+\s+(\w+)',obj('-h',f'{exe}.exe'),re.M):
    sections[name]=tuple(int(x,16) for x in (va,size,ofs))
def get(va,n):
    for base,size,ofs in sections.values():
        if base<=va and va+n<=base+size:return data[ofs+va-base:ofs+va-base+n]
    raise ValueError(hex(va))
textBase=sections['.text'][0]
def symbols():
    return {nm:(int(k),int(offset,16)) for k,offset,nm in re.findall(r'\(sec\s+(\d+)\).*?0x([a-f0-9]+) (\S+)',obj('-t',f'{exe}.obj'))}
sym=symbols()
vars=0
for addr,sect,size,nm in re.findall(r'^(\w+)\s+\w\s+O (\S+)\s+(\w+) (\S+)',obj('-t','compare.elf'),re.M):
    k,offset=sym[nm]
    if sect in ('.data','.bss'):
        assert k=={'.data':2,'.bss':3}[sect] and offset==int(addr,16),(nm,k,offset,sect,addr)
    else:assert k==5,(nm,k,sect)
    vars+=1
print(vars,'objects matched original memory classes')
for name in ['.data','.rodata','.rodata.str2.2','.rodata.cst4']:
    if name not in obj('-h','compare.elf'):continue
    tmp=root/'sec.bin'
    subprocess.run(['objcopy','--dump-section',name+'='+str(tmp),root/'compare.elf',root/'cmp.elf'],check=True)
    b=tmp.read_bytes()
    if name=='.data' and b:assert get(sections['.data'][0],len(b))==b
    elif name.startswith('.rodata.str'):
        for t in (b.decode('utf-16le')).split('\0'):
            assert (t+'\0').encode('utf-16le') in data,repr(t)
print('read/write data and all wide strings match')
for i,name in enumerate([] if exe=='setup' else ['Target','Recent1','Recent2','Recent3','Recent4']):
    base=sections['.rdata'][0]+sym['names'][1]
    pointer=struct.unpack('<Q',get(base+8*i,8))[0]
    assert get(pointer,2*len(name)+2)==(name+'\0').encode('utf-16le')
table=obj('-p',f'{exe}.exe')
assert ('Windows CUI' if exe=='console' else 'Windows GUI') in table and 'NX_COMPAT' in table and 'DYNAMIC_BASE' in table
assert int(re.search('AddressOfEntryPoint\\s+(\\w+)',table)[1],16)==sym['Start'][1]+4096
imports={fn:0x140000000+int(off,16) for off,fn in re.findall(r'^\s+([0-9a-f]{8})\s+<none>\s+0000\s+(\w+)',table,re.M)}
external={s.split()[-1] for s in read('nm','-u',root/'compare.elf').splitlines()}
assert set(imports)==external<=set(sum(dlls.values(),[]))
for fn,ptr in imports.items():
    k,offset=sym[fn];assert k==1
    stub=get(textBase+offset,6)
    assert stub[:2]==b'\xff%' and textBase+offset+6+struct.unpack('<i',stub[2:])[0]==ptr,(fn,stub)
print(len(imports),'Windows functions and import thunks valid')
def dis(fn):
    s=read('objdump','-dw','--no-show-raw-insn',root/fn)
    return {int(a,16):instr for a,instr in re.findall('^\\s*([0-9a-f]+):\\t(.+)$',s,re.M)}
windows=dis(f'{exe}.exe');linux=dis('compare.elf')
for addr,line in windows.items():
    assert '(bad)' not in line
    if (m:=re.search(r'^(?:call|j\w+)\s+0x([0-9a-f]+)',line)):assert int(m[1],16) in windows
    if (m:=re.search(r'# 0x([0-9a-f]+)',line)):
        va=int(m[1],16)
        assert any(b<=va<b+n for b,n,_ in sections.values())
        if re.search(r'^(?:lock\s+)?(xchg|mov|add|sub|inc|dec|and|or|xor|not|neg)\w*\s+(?:[^,]+,)?(?:-?0x[0-9a-f]+)?\(%rip\)\s+#',line):assert any(sections[k][0]<=va<sum(sections[k][:2]) for k in ('.data','.bss') if k in sections),line
def normal(s):
    if re.match(r'^(?:call|j\w+)\s+(0x)?[0-9a-f]',s):return s.split()[0]
    s=s.split('#')[0].strip()
    s=re.sub(r'-?0x[0-9a-f]+\(%rip\)','(%rip)',s)
    if s.startswith('xchg '):return 'xchg '+','.join(sorted(s.split()[1].split(',')))
    return s
w=list(windows.values());l=list(linux.values())
for i,s in enumerate(l):
    assert normal(s)==normal(w[i]),(i,w[i],s)
print(len(l),'instructions compared to GCC assembly, branches and write targets checked')
for fn,body in re.findall(r'\.seh_proc (\S+)([\s\S]*?)\.seh_endproc',(root/f'{exe}.asm').read_text()):
    p,body=body.split('.seh_endprologue')
    extra=re.findall(r'^\s*(pushq.*|subq\s*\$\d+, %rsp|mov(?:aps|dqa|ups|dqu)\s+%xmm(?:[6-9]|1\d+), [0-9]*\(%rsp\))',body,re.M)
    assert not extra,(fn,extra)
xml=(src/'DialMix.manifest').read_bytes()
ET.fromstring(xml)
assert xml in data and not re.findall(r'(?i)wininet|ws2_32|urlmon',table)
print('unwind info, manifest and PE resources OK')

if exe=='setup':
    for f in (root/'DialMix.exe',root/'console.exe',src.parent/'style.css',src.parent/'dark.css',src.parent/'LICENSE',src.parent/'THIRD_PARTY_NOTICES.md'):
        assert f.read_bytes() in data,f.name
    print('Setup payload matches both executables and original themes')
