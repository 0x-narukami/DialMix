from resources import resources
from assemble import root,build
import re
src=root.parent/'src'

def apis(console=False):
    dlls={}
    for header in (['platform.h','terminal.h'] if console else ['platform.h']):
        for dll,fn in re.findall(r'^API\((\w+),[^,]+,(\w+),', (src/header).read_text(),re.M):
            dlls.setdefault(dll,[]).append(fn)
    return dlls

if __name__=='__main__':
    if not (src/'i18n_data.h').exists():
        from locales import build as compile_catalogs
        compile_catalogs()
    data=resources(src)
    build(src/'DialMix.c',apis(),data)
    build(src/'console.c',apis(True),resources(src,target='console'),console=True)
    payload=[root/'DialMix.exe',root/'console.exe',src.parent/'style.css',src.parent/'dark.css',src.parent/'LICENSE',src.parent/'THIRD_PARTY_NOTICES.md']
    build(src/'setup.c',apis(),resources(src,payload))
