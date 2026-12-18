"""Offline catalogs shared with the Windows resource compiler."""
from functools import lru_cache
from pathlib import Path
import json
import os

here=Path(__file__).resolve().parent
directory=here/'locales'
if not directory.is_dir():directory=here.parent/'locales'
languages=tuple(sorted((p.stem for p in directory.glob('*.json')),key=lambda s:(s!='ru',s)))
if 'en' not in languages:languages+=('en',)
fallback='en'
override=None

def system_language():
    for key in ('LC_ALL','LC_MESSAGES','LANGUAGE','LANG'):
        value=os.environ.get(key,'')
        if value:
            code=value.split(':')[0].split('.')[0].replace('-','_').split('_')[0].lower()
            return code if code in languages else fallback
    return fallback

current=system_language()

@lru_cache(maxsize=None)
def catalog(code):
    try:
        table=json.loads((directory/(code+'.json')).read_text(encoding='utf-8-sig'))
        return table if isinstance(table,dict) else {}
    except (OSError,ValueError):
        return {}

def activate(code):
    global current
    code=override or code
    if code not in languages or not catalog(code):code=fallback
    previous=current
    current=code
    return previous!=code

def name(code):
    return catalog(code).get('_language',code)

def form(count,rule):
    n=abs(count)
    if rule=='slavic':
        if n%10==1 and n%100!=11:return 'one'
        if 2<=n%10<=4 and not 12<=n%100<=14:return 'few'
        return 'many'
    return 'one' if n==1 else 'other'

class Text(str):
    """Only tagged text is retranslated. App names and user input remain plain strings."""
    def __new__(cls,value,key,params):
        obj=super().__new__(cls,value)
        obj.key=key
        obj.params=params
        return obj
    def resolve(self):
        return tr(self.key,**self.params)

@lru_cache(maxsize=1024)
def simple(code,key):
    val=catalog(code).get(key)
    if not isinstance(val,str) or not val:val=catalog(fallback).get(key,key)
    return Text(val,key,{})

def tr(key,/,**params):
    code=current
    if not params:return simple(code,key)
    for lang in (code,fallback):
        data=catalog(lang)
        value=data.get(key)
        if isinstance(value,dict):
            value=value.get(form(params['count'],data['_plural'])) or value.get('other')
        if isinstance(value,str) and value:
            try:return Text(value.format_map(params),key,params)
            except (KeyError,ValueError,IndexError):continue
    return key

def readable(error):
    if error.args and isinstance(error.args[0],Text):return error.args[0].resolve()
    if isinstance(error,OSError):
        return tr('file_error')+' · '+str(error.filename or '')+' ('+str(error.errno)+')'
    return str(error)
