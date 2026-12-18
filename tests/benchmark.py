"""Reproducible, isolated Linux measurements. Run via /usr/bin/python3 with source root as argument."""
import time,os,sys
start=time.perf_counter()
from pathlib import Path
src=Path(sys.argv[1]).resolve()/'linux'
sys.path.insert(0,str(src))
if len(sys.argv)>2 and sys.argv[2]=='open':
    from gui import QApplication,App,Core
    a=QApplication([]);w=App(Core());w.show();a.processEvents()
    print((time.perf_counter()-start)*1000,flush=True)
    w.shutdown();sys.exit()
import resource,tempfile,cProfile,pstats,json,pty,termios,fcntl,struct,subprocess,select,gc
from statistics import median
work=tempfile.TemporaryDirectory()
root=Path(work.name);cfg=root/'config'
for k in ('XDG_CONFIG_HOME','XDG_DATA_HOME','XDG_RUNTIME_DIR','HOME'):os.environ[k]=str(cfg)
for k in ('WAYLAND_DISPLAY','DISPLAY','XDG_SESSION_TYPE'):os.environ.pop(k,None)
os.environ.update(QT_QPA_PLATFORM='offscreen',DIALMIX_BACKEND='pulse',PATH=str(root)+':/usr/bin:/bin',TESTDIR=str(root),TERM='xterm-256color')
cfg.mkdir(mode=0o700)
tool=root/'pactl';log=root/'log'
tool.write_text("""#!/bin/sh
echo "$*" >>"$TESTDIR/log"
case "$1" in
    subscribe) exec sleep 240 ;;
    -f|list) exec cat "$TESTDIR/streams" ;;
    set-*) echo "$*" >>"$TESTDIR/writes" ;;
    *) exit 2 ;;
esac
""")
tool.chmod(0o755)
streams=[dict(index=i,properties={'application.name':'Player '+str(i),'application.id':str(i),'application.process.id':100+i},volume={'mono':{'value':32768}},mute=False) for i in range(64)]
(root/'streams').write_text(json.dumps(streams))
from core import Core
import audio
c=Core();c.scan();c.select(c.rows[0]);c.change(manual=True)
data={}
def cpu():
    rs=[resource.getrusage(k) for k in (0,-1)]
    return sum(r.ru_utime+r.ru_stime for r in rs)
def proc(pid):
    d=dict(line.split(':',1) for line in Path('/proc',str(pid),'status').read_text().splitlines() if ':' in line)
    return int(d['VmRSS'].split()[0]),int(d['Threads'].strip())
def calls():return log.read_text().count('list sink-inputs')
def rate(tag,count,fn):
    samples=[]
    for j in range(count):
        clock=time.perf_counter();fn(j);samples.append(1000*(time.perf_counter()-clock))
    data[tag]=median(samples)
def cli(*args):
    return subprocess.check_output([src/'dialmix',*args])
cli('version');rate('cli_version_ms',11,lambda j:cli('version'));rate('cli_status_ms',9,lambda j:cli('status'))
rate('cli_change_ms',9,lambda j:cli('volume','+1'))
uis=[float(subprocess.check_output([sys.executable,__file__,str(src.parent),'open'])) for _ in range(7)]
data['gui_open_ms']=median(uis[1:])
def tui():
    master,slave=pty.openpty()
    fcntl.ioctl(slave,termios.TIOCSWINSZ,struct.pack('HHHH',25,100,0,0))
    now=time.perf_counter()
    p=subprocess.Popen([src/'dialmix'],stdin=slave,stdout=slave,stderr=slave)
    try:
        buf=b''
        while b'DialMix' not in buf:
            assert select.select([master],[],[],3)[0]
            buf+=os.read(master,65536)
        data['tui_open_ms']=1000*(time.perf_counter()-now)
        data['tui_rss_kb'],data['tui_threads']=proc(p.pid)
        def ticks():
            state=Path('/proc',str(p.pid),'stat').read_text().split()
            return sum(map(int,state[13:17]))/os.sysconf('SC_CLK_TCK')
        a=calls();t=ticks();now=time.perf_counter();time.sleep(12)
        data['tui_cpu']=100*(ticks()-t)/(time.perf_counter()-now)
        data['tui_scans']=calls()-a
        data['tui_rss_end_kb']=proc(p.pid)[0]
        os.write(master,b'q');assert p.wait(timeout=3)==0
    finally:
        if p.poll() is None:p.terminate();p.wait()
        os.close(slave);os.close(master)
tui()
from gui import QApplication,App,QEvent,QCoreApplication
a=QApplication([]);w=App(c);w.show();a.processEvents()
def events():
    a.processEvents();QCoreApplication.sendPostedEvents(None,QEvent.DeferredDelete)
def wait(d):
    from PyQt5.QtCore import QEventLoop,QTimer
    loop=QEventLoop();QTimer.singleShot(int(d*1000),loop.quit);loop.exec_()
wait(.8)
data['gui_rss_kb'],data['gui_threads']=proc(os.getpid())
for mode in ('idle','hidden'):
    if mode=='hidden':w.hide();wait(.5)
    before=calls();t=cpu();now=time.perf_counter()
    wait(12)
    data[mode+'_cpu']=100*(cpu()-t)/(time.perf_counter()-now)
    data[mode+'_scans']=calls()-before
w.show();wait(.45)
t=cpu();now=time.perf_counter();samples=[];count=calls()
for j in range(32):
    v=31+j%10;start=time.perf_counter();writes=root/'writes';writes.unlink(missing_ok=True)
    w.send('volume',v)
    while not writes.exists() or not writes.stat().st_size:
        wait(.002)
        assert time.perf_counter()-start<5
    samples.append((time.perf_counter()-start)*1000)
    wait(max(.001,.20-(time.perf_counter()-start)))
wait(.25);data['active_cpu']=100*(cpu()-t)/(time.perf_counter()-now)
data['gui_change_ms']=median(samples);data['active_scans']=calls()-count
w.clock.stop()
items=list(audio.pulse_rows(streams))
rate('rescan_ms',90,lambda j:c.scan())
rate('accept_ms',300,lambda j:c.accept(items))
rate('config_ms',300,lambda j:c.reload())
rate('adjust_ms',50,lambda j:c.adjust('volume',21+j%2))
w.go('mixer');events()
def cycle(j):
    for page in ('settings','look','settings','home'):w.go(page);events()
def update(j):
    c.accept(items[:63+j%2])
    if hasattr(w,'syncMixer'):w.syncMixer()
    else:w.go('mixer',preserve=True)
    events()
rate('mixer_ms',30,update)
prof=cProfile.Profile();prof.enable()
for j in range(150):c.accept(items);c.reload()
for j in range(15):update(j)
prof.disable();pstats.Stats(prof,stream=sys.stderr).strip_dirs().sort_stats('cumtime').print_stats(18)
data['rss_sweep']=[]
for j in range(251):
    cycle(j)
    if j in [0,20,50,100,150,200,250]:
        gc.collect();events()
        data['rss_sweep'].append([j,proc(os.getpid())[0],len(a.allWidgets()),len(os.listdir('/proc/self/fd'))])
data['gui_rss_end_kb']=proc(os.getpid())[0]
w.shutdown()
print(json.dumps(data,indent=2))
