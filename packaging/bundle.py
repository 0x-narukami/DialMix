from release import root,dist,legal
import hashlib,zipfile
icons=dist/'DialMix-4.2-Icons.zip'
with zipfile.ZipFile(icons,'w',zipfile.ZIP_DEFLATED) as z:
    for name in legal:z.write(root/name,name)
    z.write(root/'src/DialMix.ico','DialMix.ico')
    z.write(root/'linux/dialmix.png','DialMix.png')
    for f in sorted((root/'src/icons').glob('*.svg')):z.write(f,'SVG/'+f.name)
items=[dist/f for f in ['DialMix-4.2-Windows-x64.zip','DialMix-4.2-Console-Windows-x64.zip','DialMix-4.2-Setup-x64.exe','DialMix-4.2-Source.zip','DialMix-4.2-Linux-x86_64.tar.gz',
          'DialMix-4.2-Console-Linux-x86_64.tar.gz','dialmix_4.2-1_amd64.deb','DialMix-4.2-x86_64.AppImage']]
locales=dist/'DialMix-4.2-Locales.zip'
with zipfile.ZipFile(locales,'w',zipfile.ZIP_DEFLATED) as z:
    for name in legal:z.write(root/name,name)
    for f in sorted((root/'locales').glob('*.json')):z.write(f,'locales/'+f.name)
items.extend([locales,icons,*dist.glob('*4.2*.rpm')])
items.extend(root/name for name in legal)
out=dist/'DialMix-4.2-Full.zip'
with zipfile.ZipFile(out,'w',zipfile.ZIP_DEFLATED) as z:
    for f in items:z.write(f,f.name)
    z.writestr('SHA256SUMS.txt',''.join(hashlib.sha256(f.read_bytes()).hexdigest()+'  '+f.name+'\n' for f in items))
with zipfile.ZipFile(out) as z:assert z.testzip() is None
print('Bundle validated',out)
