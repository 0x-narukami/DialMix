"""Compile the two editable themes and the vector paths for the Windows renderer."""
import json
from pathlib import Path
import subprocess
import sys

root=Path(__file__).resolve().parents[1]
src=root/'src'
lines=['#pragma once']
for symbol,file in [('baseLight','style.css'),('baseDark','dark.css')]:
    lines.append('static const char '+symbol+'[]=')
    lines.extend(json.dumps(s,ensure_ascii=False) for s in (root/file).read_text(encoding='utf-8').splitlines(True))
    lines[-1]+=';'
(src/'themes.h').write_text('\n'.join(lines)+'\n',encoding='utf-8')
subprocess.run([sys.executable,src/'vectors.py'],check=True)
