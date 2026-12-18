import i18n
from i18n import tr
import os, json, hashlib, tempfile, ctypes as C, fcntl, re
from contextlib import contextmanager
from pathlib import Path
from audio import Audio,Failure

HERE=Path(__file__).resolve().parent
def xdg(var,default):
    path=Path(os.environ.get(var,''))
    return path if path.is_absolute() else Path.home()/default
CONFIG=xdg('XDG_CONFIG_HOME','.config')/'dialmix'
DATA=xdg('XDG_DATA_HOME','.local/share')/'dialmix'
RUNTIME=xdg('XDG_RUNTIME_DIR','.cache')/'dialmix'
ICONS=DATA/'icons'
for path in (CONFIG,DATA,RUNTIME,ICONS):path.mkdir(mode=0o700,parents=True,exist_ok=True)
FILE=CONFIG/'state.json'
lib=C.CDLL(str(HERE/'libdialmix.so'))
def atomic(file,data):
    tmp=tempfile.NamedTemporaryFile(dir=file.parent,delete=False)
    try:
        with tmp:
            tmp.write(data)
            tmp.flush()
            os.fsync(tmp.fileno())
        os.replace(tmp.name,file)
        fd=os.open(file.parent,os.O_RDONLY|os.O_DIRECTORY)
        try:os.fsync(fd)
        finally:os.close(fd)
    finally:
        Path(tmp.name).unlink(missing_ok=True)

def revision():
    try:st=FILE.stat()
    except FileNotFoundError:return None
    return st.st_ino,st.st_size,st.st_mtime_ns

def recover_config():
    # Keep the original bytes intact and never replace them on a failed backup.
    with (CONFIG/'lock').open('a') as lock:
        fcntl.flock(lock,fcntl.LOCK_EX)
        try:read_config()
        except Failure:
            backup=CONFIG/('state.broken-'+str(os.stat(FILE).st_mtime_ns)+'.json')
            if not backup.exists() or not backup.samefile(FILE):
                os.link(FILE,backup)
            atomic(FILE,(json.dumps(defaults())+'\n').encode())
            return str(backup)
    return ''

def defaults():
    return dict(language=i18n.system_language(),target='',paused=False,manual=False,step=2,order=[],recent=[],apps={},keys={},
                name='DialMix',dark=False,stockLight=False,stockDark=False,osd=True,shapes={},size={})
def read_config():
    conf=defaults()
    try:
        doc=json.loads(FILE.read_text(encoding='utf8'))
        if not isinstance(doc,dict):raise ValueError()
    except FileNotFoundError:return conf
    except (ValueError,RecursionError):
        raise Failure(tr('bad_config',path=FILE))
    for k,v in tuple(conf.items()):
        if type(doc.get(k)) is type(v):conf[k]=doc[k]
    # A state file without a language was created by a Russian-only version.
    conf['language']=doc.get('language') if doc.get('language') in i18n.languages else 'ru'
    conf['step']=min(max(conf['step'],1),10)
    conf['apps']={i:v for i,v in conf['apps'].items() if re.fullmatch('[a-f0-9]{16}',i)
                  and isinstance(v,dict) and all(isinstance(v.get(k),str) for k in ('name','binary','icon'))}
    for k in ('order','recent'):
        conf[k]=list(dict.fromkeys([i for i in conf[k] if isinstance(i,str) and i in conf['apps']]+list(conf['apps'])))
    conf['keys']={k:v for k,v in conf['keys'].items() if (k=='pause' or k in conf['apps']) and isinstance(v,str) and v}
    conf['shapes']={k:v for k,v in conf['shapes'].items() if type(v) is int and (v in (0,1) or 100<=v<=150)}
    conf['size']={k:v for k,v in conf['size'].items() if type(v) is int}
    for k,v in doc.items():
        if k not in conf:conf[k]=v
    return conf

@contextmanager
def transaction():
    with (CONFIG/'lock').open('a') as lock:
        fcntl.flock(lock,fcntl.LOCK_EX)
        c=read_config()
        before=json.dumps(c,ensure_ascii=False)
        yield c
        after=json.dumps(c,ensure_ascii=False)
        if after!=before:atomic(FILE,(after+'\n').encode())

def array(typ,values):return (typ*len(values))(*values)
def indices(conf,active,manual=None):
    known=list(conf['apps'])
    idx={v:i for i,v in enumerate(known)}
    rank=conf['order' if (conf['manual'] if manual is None else manual) else 'recent']
    n=len(active)
    order=array(C.c_uint,[idx[x] for x in rank])
    ids=array(C.c_int,[idx[x] for x in active])
    rows=(C.c_int*n)()
    scratch=(C.c_int*len(known))()
    lib.dm_sort(order,len(known),ids,n,rows,scratch)
    return known,order,ids,rows,scratch

def update_focus(conf,key):
    if key not in conf['apps'] or conf['recent'][:1]==[key]:return
    known=list(conf['apps']);mapping={v:i for i,v in enumerate(known)}
    order=array(C.c_uint,[mapping[i] for i in conf['recent']])
    if lib.dm_focus(order,len(known),mapping[key]):conf['recent']=[known[i] for i in order]

def display_name(app,default=''):
    if type(app.get('stream_index')) is int:return tr('stream_name',index=app['stream_index'])
    return app.get('name',default)

def shape_radius(shape):return 28 if shape==1 else max(0,shape-100)
def normalized(combo):
    parts=[s.strip().lower() for s in combo.split('+')]
    mods={'ctrl':'Ctrl','control':'Ctrl','shift':'Shift','alt':'Alt','win':'Super','super':'Super','meta':'Super'}
    if not 1<=len(parts)<=2 or len(parts)==2 and parts[0] not in mods:
        raise Failure(tr('key_hint'),2)
    key=parts[-1]
    names={'space':'space','pause':'Pause','tab':'Tab','insert':'Insert','home':'Home','end':'End','delete':'Delete','left':'Left','right':'Right','up':'Up','down':'Down'}
    if re.fullmatch('f([1-9]|1[0-9]|2[0-4])|[a-z0-9]',key):key=key.upper()
    elif key in names:key=names[key]
    else:raise Failure(tr('key_invalid'),2)
    return (mods[parts[0]]+'+' if len(parts)==2 else '')+key

class Core:
    def __init__(self,audio=None):
        self.audio=audio or Audio()
        self.groups={}
        self.rows=[]
        self.focus=0
        self._revision=object()
        self.reload()

    def reload(self):
        stamp=revision()
        if stamp==self._revision:return False
        self.conf=read_config()
        self._revision=stamp
        self.groups={k:v for k,v in self.groups.items() if k in self.conf['apps']}
        self.sort()
        return True

    def sort(self):
        active=list(self.groups)
        self.rows=[active[i] for i in indices(self.conf,active)[3]] if active else []

    def scan(self):
        self.accept(self.audio.scan())

    def accept(self,items):
        self.reload()
        groups={}
        by_bin={}
        for s in items:
            if s.binary:by_bin.setdefault(s.binary,set()).add(s.key)
        apps=self.conf['apps']
        for s in items:
            if s.key not in apps and s.binary and len(by_bin[s.binary])==1:
                saved=hashlib.sha256(s.binary.encode()).hexdigest()[:16]
                if saved in apps:s.key=saved
            groups.setdefault(s.key,[]).append(s)
        updates={}
        for k,group in groups.items():
            if len(group)>1:group.sort(key=lambda s:not s.playing)
            stream=group[0]
            prev=apps.get(k)
            index=stream.index if getattr(stream,'anonymous',False) else None
            if not prev or prev.get('stream_index')!=index or (prev['name'],prev['icon'],prev['binary'])!=(stream.name,stream.icon,stream.binary):
                updates[k]={'name':stream.name,'icon':stream.icon,'binary':stream.binary}
                if index is not None:updates[k]['stream_index']=index
        focus=next((s.key for s in items if self.focus and s.pid==self.focus),None)
        if updates or (focus and self.conf['recent'][:1]!=[focus]):
            with transaction() as c:
                for k,info in updates.items():
                    if k not in c['apps']:
                        c['recent'].append(k)
                        c['order'].append(k)
                    c['apps'][k]=info
                if focus:update_focus(c,focus)
            self.reload()
        changed=groups.keys()!=self.groups.keys()
        self.groups=groups
        if changed:self.sort()

    def foreground(self,pid):
        if pid<=0 or pid==os.getpid() or pid==self.focus:return
        self.focus=pid
        key=next((k for k,g in self.groups.items() if any(s.pid==pid for s in g)),None)
        if key and self.conf['recent'][:1]!=[key]:
            with transaction() as c:update_focus(c,key)
            self.reload()
    def resolve(self,query,stored=False):
        candidates=self.conf['apps'] if stored else self.groups
        if query.lstrip('@') in candidates:return query.lstrip('@')
        q=query.casefold()
        matches=[i for i in candidates if q in (self.conf['apps'][i]['name'].casefold(),self.conf['apps'][i]['binary'].casefold()) or
                 query.startswith('@') and i.startswith(query[1:]) and len(query)>1]
        if len(matches)!=1:raise Failure(tr('unique_id') if matches else tr('app_missing'),3)
        return matches[0]
    def change(self,**values):
        self.reload()
        if all(self.conf.get(k)==v for k,v in values.items()):return
        with transaction() as c:c.update(values)
        self.reload()
    def select(self,key):
        if key not in self.conf['apps']:raise Failure(tr('app_missing'),3)
        self.change(target=key,paused=False)
    def pause(self):
        with transaction() as c:c['paused']=bool(lib.dm_toggle(c['paused'],-1))
        self.reload()
    def move(self,key,pos):
        live=list(self.groups)
        if key not in live or pos<1 or pos>len(live):raise Failure(tr('position_invalid'),2)
        with transaction() as c:
            if not c['manual']:raise Failure(tr('manual_required'),2)
            if not c['apps'].keys()>=set(live):raise Failure(tr('list_changed'),5)
            known,order,ids,rows,scratch=indices(c,live,True)
            cur=list(rows).index(live.index(key))
            lib.dm_move(rows,len(live),cur,lib.dm_position(cur,pos,len(live)))
            lib.dm_store(order,len(known),ids,len(live),rows,scratch)
            c['order']=[known[i] for i in order]
        self.reload()
    def bind(self,key,combo):
        with transaction() as c:
            if combo:
                combo=normalized(combo)
                if any(k!=key and v==combo for k,v in c['keys'].items()):raise Failure(tr('key_taken'),5)
                c['keys'][key]=combo
            else:c['keys'].pop(key,None)
        self.reload()
    def reset(self):
        self.change(step=2,manual=False,paused=False,order=list(self.conf['apps']),keys={})
    def current(self):
        group=self.groups.get(self.conf['target'])
        return group[0] if group else None
    def adjust(self,command,value=None,expected=None):
        self.reload()
        if expected is not None and expected!=self.conf['target']:
            raise Failure(tr('target_changed'),5)
        group=self.groups.get(self.conf['target'])
        if not group:raise Failure(tr('no_stream'),3)
        if command=='volume':
            value=str(value)
            if not re.fullmatch('[+-]?[0-9]{1,3}',value) or abs(int(value))>100:raise Failure(tr('level_range'),2)
        force={'mute':1,'unmute':0,'toggle-mute':-1}
        mute=bool(lib.dm_toggle(group[0].muted,force.get(command,-1)))
        errors=[]
        for s in group:
            try:
                if command=='volume':
                    v=lib.dm_volume(s.volume,int(value),int(value[0] in '+-'))
                    if v!=s.volume:self.audio.set(s,'volume',v)
                elif command in force and s.muted!=mute:self.audio.set(s,'mute',mute)
            except Failure as e:errors.append(str(e))
        if errors:raise Failure('; '.join(errors))


def load_profile():
    backup=''
    try:core=Core()
    except Failure:
        backup=recover_config()
        core=Core()
    if not FILE.exists() and not i18n.override:
        with transaction() as conf:
            if not FILE.exists():atomic(FILE,(json.dumps(conf,ensure_ascii=False)+'\n').encode())
        core.reload()
    i18n.activate(core.conf['language'])
    return core,backup
