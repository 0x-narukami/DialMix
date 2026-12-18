import os,sys,gc,tempfile,time
from pathlib import Path
src=Path(__file__).resolve().parents[1]/'linux'
sys.path.insert(0,str(src))
work=tempfile.TemporaryDirectory()
for k in ('HOME','XDG_RUNTIME_DIR','XDG_DATA_HOME','XDG_CONFIG_HOME'):os.environ[k]=work.name
for k in ('DISPLAY','WAYLAND_DISPLAY','XDG_SESSION_TYPE'):os.environ.pop(k,None)
os.environ['QT_QPA_PLATFORM']='offscreen'
from gui import App,QApplication,QCoreApplication,QEvent,Core,i18n,tr,QLabel
from audio import stream
c=Core();c.accept([stream('pulse',i,{'application.name':f'Program {i}'},40,False,True) for i in range(64)])
c.select(c.rows[0])
app=QApplication([])
win=App(c);win.clock.stop();win.show();win.go('general')
start=time.monotonic();body=win.body
print('switches | RSS KiB | widgets | GC objects | file descriptors | seconds | JSON cache')
for n in range(1001):
    win.langChoice.setCurrentIndex(n%2)
    app.processEvents()
    QCoreApplication.sendPostedEvents(None,QEvent.DeferredDelete)
    assert win.body is body and win.localeCode==i18n.languages[n%2] and tr('language') in [i.text() for i in body.findChildren(QLabel)]
    if n in (20,100,500,1000):
        gc.collect()
        status=Path('/proc/self/status').read_text()
        print(n,int(status.split('VmRSS:')[1].split()[0]),len(app.allWidgets()),len(gc.get_objects()),len(os.listdir('/proc/self/fd')),round(time.monotonic()-start,2),i18n.catalog.cache_info(),flush=True)
win.shutdown()
