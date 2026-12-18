"""Repeat page transitions with an isolated home, measuring retained Python and Qt objects."""
import os,time,sys,gc,tempfile,json
from pathlib import Path
src=Path(sys.argv[1]).resolve()/'linux'
sys.path.insert(0,str(src))
work=tempfile.TemporaryDirectory()
for k in ('HOME','XDG_RUNTIME_DIR','XDG_DATA_HOME','XDG_CONFIG_HOME'):os.environ[k]=work.name
for k in ('DISPLAY','WAYLAND_DISPLAY','XDG_SESSION_TYPE'):os.environ.pop(k,None)
os.environ['QT_QPA_PLATFORM']='offscreen'
from gui import App,QApplication,QCoreApplication,QEvent,Core
from audio import stream
c=Core()
c.accept([stream('pulse',i,{'application.name':f'Program {i}'},40,False,True) for i in range(64)])
c.select(c.rows[0])
app=QApplication([])
win=App(c);win.clock.stop();win.show()
start=time.monotonic()
for n in range(1001):
    for page in ('settings','look','settings','home'):
        win.go(page)
        app.processEvents()
        QCoreApplication.sendPostedEvents(None,QEvent.DeferredDelete)
    if n%100==0 or n==20:
        gc.collect()
        status=Path('/proc/self/status').read_text()
        print(json.dumps(dict(cycles=n,rss_kib=int(status.split('VmRSS:')[1].split()[0]),
              widgets=len(app.allWidgets()),gc_objects=len(gc.get_objects()),fds=len(os.listdir('/proc/self/fd')),
              seconds=round(time.monotonic()-start,2))),flush=True)
win.shutdown()
