"""Per-stream backends. No sink, default-output or system volume operations."""
from i18n import tr
import hashlib, json, os, re, shutil, subprocess

class Failure(Exception):
    def __init__(self, text, code=4):
        self.code = code
        super().__init__(text)

def run(*args, timeout=3):
    try:
        p = subprocess.run(args, capture_output=True, timeout=timeout, encoding='utf8',
                           errors='replace', env={**os.environ,'LC_ALL':'C'})
    except (OSError,subprocess.TimeoutExpired) as e:
        raise Failure(tr('service_error')+' · '+args[0]) from e
    if p.returncode:
        raise Failure(tr('service_error')+f' · {args[0]} ({p.returncode})')
    return p.stdout

def clean(value):
    return ''.join(c for c in str(value or '') if c.isprintable())[:240].strip()

class Stream:
    __slots__=('backend','index','name','key','pid','binary','icon','volume','muted','playing','anonymous')
    def __init__(self,backend,index,name,key,pid,binary,icon,volume,muted,playing):
        self.anonymous=False
        self.backend=backend
        self.index=index
        self.name=name
        self.key=key
        self.pid=pid
        self.binary=binary
        self.icon=icon
        self.volume=volume
        self.muted=muted
        self.playing=playing

def stream(backend,index,props,level,muted,active):
    binary=clean(props.get('application.process.binary'))
    appid=clean(props.get('application.id'))
    name=clean(props.get('application.name')) or os.path.basename(binary) or appid or clean(props.get('node.name')) or clean(props.get('media.name'))
    anonymous=not name
    if anonymous:name='Stream '+str(index)  # Keep the pre-4.2 identity and CLI automation value.
    try: pid=int(props.get('application.process.id') or props.get('pipewire.sec.pid') or 0)
    except (TypeError,ValueError,OverflowError): pid=0
    name=name.removesuffix('.exe').removesuffix('.EXE')
    name=name[:1].upper()+name[1:]
    identity=appid or binary or name
    key=hashlib.sha256(identity.encode()).hexdigest()[:16]
    item=Stream(backend,int(index),name,key,pid,binary,clean(props.get('application.icon-name')) or appid or binary,
                  max(0,round(level)),bool(muted),bool(active))
    item.anonymous=anonymous
    return item

def pulse_rows(doc):
    for item in doc:
        if 'index' not in item:continue
        vols=[float(v['value'])*100/65536 if 'value' in v else float(v['value_percent'].strip('%'))
              for v in item.get('volume',{}).values() if isinstance(v,dict)]
        if vols: yield stream('pulse', item['index'],item.get('properties') or {},max(vols),
                              item.get('mute',False),not item.get('corked',False))

def pulse_legacy(text):
    for block in re.split(r'(?m)^Sink Input #',text)[1:]:
        props=dict(re.findall(r'(?m)^\s*([\w.-]+) = "(.*?)"\s*$',block))
        vals=re.findall(r'(\d+)%',next((s for s in block.splitlines() if s.lstrip().startswith('Volume:')),''))
        if vals:yield stream('pulse',int(block.splitlines()[0]),props,max(map(int,vals)),'Mute: yes' in block,'Corked: yes' not in block)

def pipewire_rows(doc):
    for obj in doc:
        info=obj.get('info') or {}
        props=info.get('props') or {}
        if props.get('media.class')!='Stream/Output/Audio':continue
        index=int(obj['id'])
        try:v=run('wpctl','get-volume',str(index))
        except Failure:continue
        m=re.search(r'Volume:\s*(\d+(?:\.\d+)?)',v)
        if m:yield stream('pipewire',index,props,float(m[1])*100,'MUTED' in v,info.get('state')=='running')

class Audio:
    def __init__(self):
        self.preferred=os.getenv('DIALMIX_BACKEND','auto')
        self.used=''
        self.legacy=False
    def scan(self):
        errors=[]
        if self.preferred in ('auto','pulse') and shutil.which('pactl'):
            try:
                if self.legacy:
                    result=list(pulse_legacy(run('pactl','list','sink-inputs')))
                else:
                    try:
                        result=list(pulse_rows(json.loads(run('pactl','-f','json','list','sink-inputs'))))
                    except (Failure,ValueError,TypeError,KeyError,AttributeError,OverflowError):
                        result=list(pulse_legacy(run('pactl','list','sink-inputs')))
                        self.legacy=True
                self.used='pulse'
                return result
            except (Failure,ValueError,TypeError,AttributeError,IndexError,OverflowError) as e:errors.append(str(e))
        if self.preferred in ('auto','pipewire') and shutil.which('pw-dump') and shutil.which('wpctl'):
            try:
                result=list(pipewire_rows(json.loads(run('pw-dump'))))
                self.used='pipewire'
                return result
            except (Failure,ValueError,KeyError,TypeError,AttributeError,OverflowError) as e:errors.append(str(e))
        raise Failure(tr('audio_unavailable'))
    def set(self,s,prop,value):
        level=prop=='volume'
        arg=str(value)+'%' if level else str(int(value))
        if s.backend=='pulse':run('pactl','set-sink-input-'+prop,str(s.index),arg)
        else:run('wpctl','set-'+prop,str(s.index),arg)
        setattr(s,'volume' if level else 'muted',value)

class AudioWatch:
    """One event source per live interface. Always reconcile after a disconnect."""
    def __init__(self):
        self.child=None
        self.backend=''
        self.retry=0
        self.buffer=b''
        self.error=''
    def start(self,backend,now):
        if self.child and backend!=self.backend:self.close()
        if self.child or not backend or now<self.retry:return
        command=['pactl','subscribe'] if backend=='pulse' else ['pw-mon']
        self.retry=now+15
        try:
            self.child=subprocess.Popen(command,stdin=subprocess.DEVNULL,stdout=subprocess.PIPE,
                stderr=subprocess.DEVNULL,env={**os.environ,'LC_ALL':'C'})
            os.set_blocking(self.child.stdout.fileno(),False)
            self.backend=backend
            self.error=''
        except OSError as e:
            self.close()
            self.error=tr('audio_poll')
    def interval(self,hidden=False):
        if self.child:return 20 if hidden else 8
        return 2.5 if hidden else .65
    def changed(self):
        if not self.child:return False
        dirty=False
        for _ in range(8):
            try:block=os.read(self.child.stdout.fileno(),65536)
            except BlockingIOError:break
            if not block:
                self.error=tr('audio_lost')
                self.close()
                return True
            if self.backend=='pipewire':
                dirty=True
                continue
            lines=(self.buffer+block).split(b'\n')
            self.buffer=lines.pop()[-256:]
            dirty |= any(b' on sink-input ' in line or b' on sink ' in line or
                         b' on server ' in line or b' on card ' in line for line in lines)
        return dirty
    def close(self):
        if self.child:
            p=self.child;self.child=None
            p.stdout.close()
            if p.poll() is None:
                p.terminate()
                try:p.wait(timeout=.35)
                except subprocess.TimeoutExpired:p.kill();p.wait()
        self.buffer=b''
