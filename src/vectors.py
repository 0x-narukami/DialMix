"""Pack the 24-unit absolute M/L/C/Z SVG paths into fixed-point drawing commands."""
from pathlib import Path
import re
import xml.etree.ElementTree as ET
root=Path(__file__).parent
aliases=dict(zip("settings mixer edit keyboard check previous next chevron-down app-placeholder volume grip-vertical".split(),"GEAR MIX PEN KEYS TICK LEFT RIGHT CHEVRON APP AUDIO GRIP".split()))
names=[]
offsets=[]
data=[]
for f in sorted((root/'icons').glob('*.svg')):
    names.append('I_'+aliases.get(f.stem,f.stem.upper()))
    offsets.append(len(data))
    path=ET.parse(f).getroot()[0].attrib['d']
    assert not re.search(r'[^MLCZ0-9., +\-]',path)
    tokens=iter(re.findall(r'[MLCZ]|-?\d+(?:\.\d+)?',path))
    for op in tokens:
        data.append(' MLCZ'.index(op))
        data.extend(round(float(next(tokens))*1000) for _ in range(dict(M=2,L=2,C=6,Z=0)[op]))
    data.append(0)
with (root/'vectors.h').open('w') as f:
    print('// Generated from icons/*.svg by vectors.py',file=f)
    print('enum {'+', '.join(names)+'};',file=f)
    for symbol,items in [('offsetsSvg',offsets),('pathsSvg',data)]:
        print('static const short '+symbol+'[]={',file=f)
        for pos in range(0,len(items),18):print('    '+','.join(map(str,items[pos:pos+18]))+',',file=f)
        print('};',file=f)
