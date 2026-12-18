"""One owner per login. X11 passive grabs, Wayland portal or desktop bindings."""
from i18n import tr
import ctypes as C, fcntl, json, os, re, shutil, time, uuid, select
from core import RUNTIME
from audio import run, Failure

MEDIA={'up':'XF86AudioRaiseVolume','down':'XF86AudioLowerVolume'}
WAYLAND=bool(os.getenv('WAYLAND_DISPLAY') or os.getenv('XDG_SESSION_TYPE')=='wayland')
def focus_pid():
    try:
        if WAYLAND:
            if os.getenv('HYPRLAND_INSTANCE_SIGNATURE'):
                return int(json.loads(run('hyprctl','activewindow','-j',timeout=.45)).get('pid',0))
            if os.getenv('SWAYSOCK'):
                queue=[json.loads(run('swaymsg','-t','get_tree','-r',timeout=.45))]
                while queue:
                    n=queue.pop()
                    if n.get('focused'):return int(n.get('pid') or 0)
                    queue+=n.get('nodes',[])+n.get('floating_nodes',[])
            if shutil.which('kdotool'):return int(run('kdotool','getactivewindow','getwindowpid',timeout=.5))
            return -1
        if os.getenv('DISPLAY') and shutil.which('xprop'):
            match=re.search(r'0x[0-9a-fA-F]+',run('xprop','-root','_NET_ACTIVE_WINDOW',timeout=.4))
            if not match:return 0
            value=run('xprop','-id',match[0],'_NET_WM_PID',timeout=.4)
            return int(value.split('=')[-1].strip()) if '=' in value else 0
    except (Failure,ValueError,TypeError,AttributeError):return 0
    return -1

class XKey(C.Structure):
    _fields_=[('type',C.c_int),('serial',C.c_ulong),('send_event',C.c_int),('display',C.c_void_p),
              ('window',C.c_ulong),('root',C.c_ulong),('subwindow',C.c_ulong),('time',C.c_ulong),
              ('x',C.c_int),('y',C.c_int),('xroot',C.c_int),('yroot',C.c_int),
              ('state',C.c_uint),('code',C.c_uint),('pad',C.c_long*24)]
class XKeys:
    def __init__(self,fire,report):
        self.fire=fire;self.report=report
        x=self.x=C.CDLL('libX11.so.6')
        ptr=C.c_void_p;ul=C.c_ulong;i=C.c_int
        for name,result,args in [('XOpenDisplay',ptr,[C.c_char_p]),('XDefaultRootWindow',ul,[ptr]),
          ('XConnectionNumber',i,[ptr]),('XInternAtom',ul,[ptr,C.c_char_p,i]),
          ('XGetWindowProperty',i,[ptr,ul,ul,C.c_long,C.c_long,i,ul,ptr,ptr,ptr,ptr,ptr]),
          ('XFree',i,[ptr]),('XSelectInput',i,[ptr,ul,C.c_long]),
          ('XStringToKeysym',ul,[C.c_char_p]),('XKeysymToKeycode',C.c_ubyte,[ptr,ul]),
          ('XSetErrorHandler',ptr,[ptr]),('XGrabKey',i,[ptr,i,C.c_uint,ul,i,i,i]),
          ('XUngrabKey',i,[ptr,i,C.c_uint,ul]),('XSync',i,[ptr,i]),('XPending',i,[ptr]),
          ('XNextEvent',i,[ptr,ptr]),('XCloseDisplay',i,[ptr])]:
            fn=getattr(x,name);fn.restype=result;fn.argtypes=args
        self.d=x.XOpenDisplay(None)
        if not self.d:raise Failure(tr('x_missing'))
        self.root=x.XDefaultRootWindow(self.d);self.bound={}
        self.fd=x.XConnectionNumber(self.d)
        self.active=x.XInternAtom(self.d,b'_NET_ACTIVE_WINDOW',0)
        self.pid=x.XInternAtom(self.d,b'_NET_WM_PID',0)
        self.dirty=True;self.cached=0
        x.XSelectInput(self.d,self.root,1<<22)
        def conflict(d,e):
            self.failed=True;return 0
        self.handler=C.CFUNCTYPE(i,ptr,ptr)(conflict)
    def property32(self,window,atom):
        actual=C.c_ulong();bits=C.c_int();count=C.c_ulong();extra=C.c_ulong()
        data=C.POINTER(C.c_ulong)()
        rc=self.x.XGetWindowProperty(self.d,window,atom,0,1,0,0,C.byref(actual),
            C.byref(bits),C.byref(count),C.byref(extra),C.byref(data))
        try:return data[0] if not rc and data and count.value and bits.value==32 else 0
        finally:
            if data:self.x.XFree(data)
    def focus(self):
        if not self.dirty:return self.cached
        old=self.x.XSetErrorHandler(self.handler)
        try:
            window=self.property32(self.root,self.active)
            self.cached=self.property32(window,self.pid) if window else 0
            self.dirty=False
            return self.cached
        finally:self.x.XSetErrorHandler(old)
    def bind(self,bindings):
        x,d=self.x,self.d
        old=x.XSetErrorHandler(self.handler)
        try:
            x.XUngrabKey(d,0,1<<15,self.root);self.bound.clear()
            for action,combo in bindings.items():
                parts=combo.split('+');mod={'Shift':1,'Ctrl':4,'Alt':8,'Super':64}.get(parts[0],0)
                ks=x.XStringToKeysym(parts[-1].encode());code=x.XKeysymToKeycode(d,ks)
                self.failed=not code
                if code:
                    for mask in (0,2,16,18):x.XGrabKey(d,code,mod|mask,self.root,0,1,1)
                    x.XSync(d,0)
                if self.failed:
                    if code:
                        for mask in (0,2,16,18):x.XUngrabKey(d,code,mod|mask,self.root)
                    self.report(tr('key_conflict',key=combo))
                else:self.bound[code,mod]=action
            x.XSync(d,0)
        finally:x.XSetErrorHandler(old)
    def pump(self):
        e=XKey()
        while self.x.XPending(self.d):
            self.x.XNextEvent(self.d,C.byref(e))
            if e.type==28 and e.root==self.active:self.dirty=True
            if e.type==2:
                action=self.bound.get((e.code,e.state & ~(2|16)))
                if action:self.fire(action)
    def close(self):
        if self.d:self.x.XCloseDisplay(self.d);self.d=None

class Portal:
    bus='org.freedesktop.portal.Desktop'
    path='/org/freedesktop/portal/desktop'
    interface='org.freedesktop.portal.GlobalShortcuts'
    def __init__(self,fire,report):
        from gi.repository import Gio, GLib
        self.Gio=Gio;self.GLib=GLib;self.V=GLib.Variant
        self.conn=Gio.bus_get_sync(Gio.BusType.SESSION,None)
        self.fire=fire;self.report=report;self.session=None;self.tokens=[]
        self.listen(self.interface,'Activated',self.path,self.activated)
    def listen(self,iface,signal,path,callback):
        def event(conn,sender,p,itf,s,params,*unused):
            try:callback(*params.unpack())
            except Exception as e:self.report(tr('portal_error'))
        self.tokens.append(self.conn.signal_subscribe(self.bus,iface,signal,path,None,0,event))
    def request(self,name,params,token,callback):
        path=self.path+'/request/'+self.conn.get_unique_name()[1:].replace('.','_')+'/'+token
        self.listen('org.freedesktop.portal.Request','Response',path,callback)
        self.conn.call_sync(self.bus,self.path,self.interface,name,params,None,0,2000,None)
    def bind(self,bindings):
        self.closeSession()
        for signal in self.tokens[1:]:self.conn.signal_unsubscribe(signal)
        del self.tokens[1:]
        self.bindings=bindings
        token='dm'+uuid.uuid4().hex;self.current=token
        if not bindings:return
        def created(result,opts):
            if token!=self.current:return
            if result:raise Failure(tr('portal_denied'))
            self.session=opts['session_handle']
            items=[]
            for key,combo in bindings.items():
                trigger=combo.replace('Ctrl+','CTRL+').replace('Alt+','ALT+').replace('Shift+','SHIFT+').replace('Super+','LOGO+')
                if len(trigger.split('+')[-1])==1:trigger=trigger[:-1]+trigger[-1].lower()
                props={'description':self.V('s','DialMix · '+{'up':tr('louder'),'down':tr('quieter'),'pause':tr('pause')}.get(key,key)+' · '+combo),'preferred_trigger':self.V('s',trigger)}
                items.append((key,props))
            def bound(result,data):
                if result or len(data.get('shortcuts',[]))!=len(items):self.report(tr('portal_partial'))
            self.request('BindShortcuts',self.V('(oa(sa{sv})sa{sv})',(self.session,items,'',{'handle_token':self.V('s',token+'b')})),token+'b',bound)
        self.request('CreateSession',self.V('(a{sv})',({'handle_token':self.V('s',token),'session_handle_token':self.V('s',token+'s')},)),token,created)
    def activated(self,session,action,*args):
        if session==self.session:self.fire(action)
    def pump(self):
        main=self.GLib.MainContext.default()
        for _ in range(8):
            if not main.pending():break
            main.iteration(False)
    def closeSession(self):
        if self.session:self.conn.call(self.bus,self.session,'org.freedesktop.portal.Session','Close',None,None,0,1000,None,None)
        self.session=None
    def close(self):
        self.current='';self.closeSession()
        for t in self.tokens:self.conn.signal_unsubscribe(t)

class Controls:
    def __init__(self,core,gui=False):
        self.core=core;self.gui=gui;self.next=0;self.last=None;self.owner=None;self.driver=None;self.warning=''
        self.focus_warning='';self.on_volume=lambda:None
        self.on_step=None;self.focus_request=None
    def report(self,text):self.warning=text
    def fire(self,action):
        try:
            self.core.reload()
            if action=='pause':self.core.pause()
            elif self.core.conf['paused']:return
            elif action in MEDIA:
                value=('+' if action=='up' else '-')+str(self.core.conf['step'])
                if self.on_step:
                    self.on_step(value)
                    return
                self.core.scan()
                self.core.adjust('volume',value)
                self.on_volume()
            elif action in self.core.conf['keys']:self.core.select(action);self.on_volume()
        except Failure as e:self.report(str(e))
    def wait(self,delay):
        fd=getattr(self.driver,'fd',None)
        if isinstance(fd,int):select.select([fd],[],[],delay)
        else:time.sleep(delay)
    def accept_focus(self,pid):
        if pid<0:self.focus_warning=tr('focus_missing')
        else:
            self.focus_warning=''
            self.core.foreground(pid)
    def tick(self):
        try:
            if self.driver and not (self.gui and WAYLAND):self.driver.pump()
            if time.monotonic()<self.next:return
            self.next=time.monotonic()+.45
            self.core.reload()
            if self.owner is None:
                if not (os.getenv('DISPLAY') or WAYLAND):
                    self.report(tr('no_desktop'));return
                if WAYLAND and not self.gui:
                    self.report(tr('wayland_help'))
                    self.core.foreground(focus_pid());return
                f=(RUNTIME/'controls.lock').open('w')
                try:fcntl.flock(f,fcntl.LOCK_EX|fcntl.LOCK_NB)
                except BlockingIOError:f.close();self.report(tr('keys_owned'));return
                self.owner=f;self.warning=''
                try:self.driver=(Portal if WAYLAND else XKeys)(self.fire,self.report)
                except Exception:
                    self.owner.close();self.owner=None;self.next=time.monotonic()+10
                    raise
            c=self.core.conf
            bindings={'pause':c['keys']['pause']} if 'pause' in c['keys'] else {}
            if not c['paused']:
                if c['target']:bindings.update(MEDIA)
                bindings.update(c['keys'])
            if self.driver and bindings!=self.last:
                self.last=bindings;self.warning='';self.driver.bind(bindings)
            if not WAYLAND and isinstance(getattr(self.driver,'fd',None),int):
                self.accept_focus(self.driver.focus())
            elif self.focus_request:self.focus_request()
            else:self.accept_focus(focus_pid())
        except Exception as e:
            self.report(tr('keys_unavailable'))
    def close(self):
        if self.driver:self.driver.close();self.driver=None
        if self.owner:self.owner.close();self.owner=None
