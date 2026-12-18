import re
p=open('platform.h').read()+'\n'+open('terminal.h').read()
s=open('checks/ui-test.c').read()+open('tests.c').read()
extra=''
with open('checks/stubs.h','w') as f:
 for ret,name,args in re.findall(r'^API\(\w+,([^,]+),(\w+),\((.*)\)\);',p,re.M):
    if name=='GetStdHandle':print('#ifdef DM_CONSOLE',file=f)
    if re.search('^'+re.escape(ret)+' '+name+r'\(',s,re.M):continue
    fake='(H)(P)3' if ret=='H' else 'L""' if ret=='Str' else '1' if name in ['Shell_NotifyIconW','IsWindowEnabled'] else '0'
    body='return '+fake+';' if ret!='void' else ''
    spec=re.search('^'+re.escape(ret)+' '+name+r'\(',extra,re.M)
    if spec:print('#ifndef RENDER',file=f)
    print(f'{ret} {name}({args}){{{body}}}',file=f)
    if spec:print('#endif',file=f)
 print('#endif',file=f)
