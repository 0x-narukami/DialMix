import re,ctypes as ct,pathlib as pl,subprocess
from ctypes import c_char_p as S,c_void_p as P,c_int as I
root=pl.Path(__file__).resolve().parent
lib=ct.CDLL('libLLVM.so.19.1')
def run(name,r= None,*args):
    f=getattr(lib,'LLVM'+name)
    f.restype=r
    f.argtypes=[type(x) if type(x)!=bytes else S for x in args]
    return f(*args)
def assemble(src,path):
    for part in ('TargetInfo','Target','TargetMC','AsmParser','AsmPrinter'):run('InitializeX86'+part)
    triple=b'x86_64-pc-windows-msvc'
    msg=S()
    t=P()
    if run('GetTargetFromTriple',I,triple,ct.pointer(t),ct.pointer(msg)): raise RuntimeError(msg.value)
    machine=P(run('CreateTargetMachine',P,t,triple,b'generic',b'',I(2),I(0),I(0)))
    module=P(run('ModuleCreateWithName',P,b'app'))
    run('SetTarget',None,module,triple)
    asm=src.encode()
    run('SetModuleInlineAsm2',None,module,asm,ct.c_size_t(len(asm)))
    if run('TargetMachineEmitToFile',I,machine,module,str(path).encode(),I(1),ct.pointer(msg)):raise RuntimeError(msg.value)
    assert path.stat().st_size>100
def imports(dlls):
    a=['.text']
    for d,funcs in dlls.items():
        a.append(".text")
        for f in funcs:a.extend([f'{f}:',f'jmpq *IAT_{f}(%rip)'])
        a.extend(['.section .idata$2,"dw"',f'.rva INT_{d}', '.long 0,0',f'.rva name_{d}',f'.rva IAT_{d}'])
        for idx,tag in [(4,'INT'),(5,'IAT')]:
            a.extend([f'.section .idata${idx},"dw"'.replace(chr(92),''),'.p2align 3',f'{tag}_{d}:'])
            for f in funcs:a.extend([f'{tag}_{f}:',f'.rva hint_{f}', '.long 0'])
            a.append('.quad 0')
        a.append('.section .idata$6,"dw"')
        for f in funcs:a.extend(['.p2align 1',f'hint_{f}:','.short 0',f'.asciz "{f}"'])
        a.extend(['.section .idata$7,"dw"',f'name_{d}:',f'.asciz "{d}.dll"'])
    return '\n'.join(a)+'\n'
def convert(src):
    out=[]
    bss=['.bss']
    func=None
    prolog=False
    for line in src.splitlines():
        s=line.strip()
        if s.startswith('.type') and '@function' in s:
            func=s.split()[1].strip(',')
            out.append('.seh_proc '+func)
            continue
        if s.startswith('.cfi_startproc'):
            prolog=True
            continue
        if s.startswith('.cfi_endproc'):
            out.append('.seh_endproc')
            func=None
            continue
        if s.startswith(('.type','.size','.cfi','.file','.ident')): continue
        if s.startswith('.section'):
            section=s.split()[1].split(',')[0]
            if section.startswith(('.rodata','.data.rel.ro')):line='.section .rdata,"dr"'
            elif section.startswith('.data'):line='.data'
            elif section.startswith('.note'):continue
            elif section.startswith('.text'):line='.text'
            else:raise ValueError(s)
        if s.startswith('.local'): continue
        if s.startswith('.comm'):
            name,sz,al=s.split()[1].split(',')
            bss.extend([f'.balign {al}',f'{name}:',f'.zero {sz}'])
            continue
        if s.startswith('.align'):line=line.replace('.align','.balign')
        line=line.replace('@PLT','')
        if func and prolog and not s.startswith('.') and not s.endswith(':'):
            adj=None
            if re.match(r'pushq\s+%\w+',s): adj='.seh_pushreg '+s.split()[1]
            elif re.match(r'subq\s+\$\d+, %rsp',s):adj='.seh_stackalloc '+s.split('$')[1].split(',')[0]
            elif (m:=re.search(r'mov(?:aps|dqa|ups)\s+%xmm(\d+), (\d*)\(%rsp\)',s)):adj=f'.seh_savexmm %xmm{m[1]}, {m[2] or 0}'
            if adj:
                out.extend([line,adj])
                continue
            out.append('.seh_endprologue')
            prolog=False
        out.append(line)
    return '\n'.join(out+bss)+'\n'
def build(src,dlls,res='',entry='Start',console=False):
    out=root/src.stem
    subprocess.run(['gcc','-S','-std=c11','-mabi=ms','-mno-red-zone','-fshort-wchar','-fpie','-ffreestanding','-fno-jump-tables','-fno-strict-aliasing','-fno-stack-protector','-fno-ident','-maccumulate-outgoing-args','-fno-shrink-wrap','-fno-shrink-wrap-separate','-fno-reorder-blocks-and-partition','-fno-schedule-insns','-fno-schedule-insns2','-fomit-frame-pointer','-Os','-Wall','-Wextra','-Werror','-Wno-unused-function','-Wno-unused-variable','-Wframe-larger-than=3000','-o',out.with_suffix('.s'),src],check=True)
    s=out.with_suffix('.s').read_text()
    symbols=out.with_suffix('.elf')
    subprocess.run(['gcc','-c',out.with_suffix('.s'),'-o',symbols],check=True)
    used={line.split()[-1] for line in subprocess.check_output(['nm','-u',symbols],text=True).splitlines()}
    missing=used.difference(*dlls.values())
    if missing:raise ValueError(f'Undeclared imports {missing}')
    required={d:[f for f in names if f in used] for d,names in dlls.items() if used.intersection(names)}
    asm=convert(s)+imports(required)+res
    out.with_suffix('.asm').write_text(asm)
    assemble(asm,out.with_suffix('.obj'))
    subprocess.run(['ld','-mi386pep','--subsystem','console:6.02' if console else 'windows:6.02','--no-insert-timestamp','--nxcompat','--dynamicbase','--high-entropy-va','-s','-e',entry,'-o',out.with_suffix('.exe'),out.with_suffix('.obj')],check=True)
