from struct import pack,unpack_from

def makegroup(src):
    raw=(src/'DialMix.ico').read_bytes()
    signature,kind,count=unpack_from('<HHH',raw)
    if signature or kind!=1 or not count:raise ValueError('Invalid ICO')
    group=raw[:6]
    icons={}
    for i in range(count):
        pos=6+16*i
        length,offset=unpack_from('<II',raw,pos+8)
        if not length or offset+length>len(raw):raise ValueError('Truncated icon')
        icons[i+1]=raw[offset:offset+length]
        group+=raw[pos:pos+12]+pack('<H',i+1)
    return icons,group

def version(target):
    def align(b):return b+b'\0'*(-len(b)%4)
    def wide(t):return (t+'\0').encode('utf-16le')
    def item(name,value=b'',children=(),type=1):
        l=len(value)//(2 if type else 1)
        b=align(pack('<HHH',0,l,type)+wide(name))+value
        for child in children:b=align(b)+child
        return pack('<H',len(b))+b[2:]
    desc={'LegalCopyright':'Copyright (c) 2026 narukami','Comments':'SPDX-License-Identifier: MIT','FileDescription':'DialMix - Application volume control','FileVersion':'4.2.0','InternalName':'DialMix','OriginalFilename':'DialMix.exe','ProductName':'DialMix','ProductVersion':'4.2.0'}
    if target=='setup':
        desc.update(FileDescription='DialMix Setup',InternalName='DialMix Setup',OriginalFilename='Setup.exe')
    elif target=='console':
        desc.update(FileDescription='DialMix Console',InternalName='DialMix Console',OriginalFilename='dialmix.exe')
    words=[item(k,wide(v)) for k,v in desc.items()]
    string=item('StringFileInfo',b'',[item('040904B0',b'',words)])
    var=item('VarFileInfo',b'',[item('Translation',pack('<HH',1033,1200),(),0)])
    fixed=pack('<13I',0xFEEF04BD,65536,262146,0,262146,0,0x3f,0,0x40004,1,0,0,0)
    return item('VS_VERSION_INFO',fixed,[string,var],0)
def resources(src,payload=None,target='desktop'):
    icons,group=makegroup(src)
    types={3:icons,14:{101:group},16:{1:version("setup" if payload else target)},24:{1:(src/'DialMix.manifest').read_bytes()}}
    if payload:
        types[10]={200+i:f.read_bytes() for i,f in enumerate(payload)}
    else:
        types[10]={300+i:(src.parent/f).read_bytes() for i,f in enumerate(('LICENSE','THIRD_PARTY_NOTICES.md'))}
    types=dict(sorted(types.items()))
    lines=['.section .rsrc,"dr"','.p2align 2','rsrcbase:']
    def directory(name,items,sub=True):
        lines.extend([f'{name}:','.long 0,0,0',f'.short 0,{len(items)}'])
        for id,ref in items:
            lines.append(f'.long {id}, {ref} - rsrcbase + {0x80000000 if sub else 0}')
    directory('rootdir',[(k,'type%d'%k) for k in types])
    leaves=[]
    for k,obj in types.items():
        directory('type%d'%k,[(id,f'lang{k}_{id}') for id in obj])
        for id,b in obj.items():
            n=f'{k}_{id}'
            directory('lang'+n,[(1033,'entry'+n)],False)
            leaves.append((n,b))
    for n,b in leaves:
        lines.extend([f'entry{n}:',f'.rva content{n}', f'.long {len(b)},0,0'])
    for n,b in leaves:
        lines.extend(['.p2align 2',f'content{n}:'])
        for i in range(0,len(b),64):lines.append('.byte '+','.join(map(str,b[i:i+64])))
    return '\n'.join(lines)+'\n'
