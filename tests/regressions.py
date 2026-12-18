"""Regression cases for interrupted saves, session changes, theme reload and event delivery."""
import os
os.environ.pop('LC_ALL',None)
os.environ['LC_MESSAGES']='ru_RU.UTF-8'
import sys,os,select,time,json,tempfile,subprocess
from pathlib import Path
from unittest.mock import patch
src=Path(__file__).resolve().parents[1]/'linux'
sys.path.insert(0,str(src))
work=tempfile.TemporaryDirectory()
root=Path(work.name)
for k in ('XDG_RUNTIME_DIR','XDG_CONFIG_HOME','XDG_DATA_HOME','HOME'):os.environ[k]=str(root)
for k in ('DISPLAY','WAYLAND_DISPLAY','XDG_SESSION_TYPE'):os.environ.pop(k,None)
os.environ.update(QT_QPA_PLATFORM='offscreen',DIALMIX_BACKEND='pulse',PATH=str(root)+':/usr/bin:/bin')
import audio,core
from gui import App,QApplication,QPushButton,QLabel,QCoreApplication,QEvent
from ui import Skin,read_image
from core import Core,FILE,CONFIG,Failure
def expect_error(error,fn):
    try:fn()
    except error:return
    raise AssertionError('Expected '+error.__name__)
FILE.write_bytes(b'{"broken":\xff')
expect_error(Failure,Core)
backup=Path(core.recover_config())
assert backup.read_bytes()==b'{"broken":\xff' and Core().conf['step']==2
before=set(CONFIG.iterdir())
with patch('os.replace',side_effect=OSError('full')):
    expect_error(OSError,lambda:Core().change(step=7))
assert set(CONFIG.iterdir())==before and Core().conf['step']==2
FILE.write_text(json.dumps({'order':[[],None],'recent':[7],'step':999,'shapes':{'all':135,'logo':1,'bad':999},'userField':'retain'}))
c=Core()
assert c.conf['step']==10 and c.conf['shapes']=={'all':135,'logo':1}
rows=[audio.stream('pulse',i,{'application.name':f'Program {i}'},40,False,True) for i in range(4)]
c.accept(rows);c.select(rows[0].key);c.change(manual=True)
with patch.object(core,'atomic',side_effect=AssertionError('unexpected disk write')):
    for _ in range(100):c.accept(rows);c.reload();c.change(manual=True)
assert json.loads(FILE.read_text())['userField']=='retain'
other=Core()
other.select(rows[1].key)
with patch.object(c.audio,'set') as send:
    expect_error(Failure,lambda:c.adjust('volume','+3',expected=rows[0].key))
    send.assert_not_called()
first,second=c.rows[:2]
c.change(shapes={'logo':1,'all':135,first:122})
c.accept([]);assert not c.rows and c.current() is None
c.accept(rows);assert c.current().key==second
print('Configuration backup, failed replacement, no-op writes, stale target and stream recovery OK')
app=QApplication([])
bad=root/'bad.png';bad.write_bytes(b'not a png');assert read_image(bad).isNull()
file=CONFIG/'style.css'
for raw in [b'\xff',b'x'*65537,b'.window { color: #123;',b'.window{color:1.9.3;}']:
    file.write_bytes(raw)
    skin=Skin(False)
    assert skin.warning and skin.get('window','color')=='#172941' and file.read_bytes()==raw
file.write_text('.window {color: #010203;}')
assert Skin(False).get('window','color')=='#010203'
win=App(c);win.clock.stop();win.show()
def events():
    app.processEvents()
    QCoreApplication.sendPostedEvents(None,QEvent.DeferredDelete)
def click(tip):
    btn=next(b for b in win.body.findChildren(QPushButton) if b.toolTip()==tip)
    btn.click();events()
win.go('mixer');events()
keep=win.rowWidgets[first]
c.accept(rows[:-1]);win.syncMixer();events()
assert win.rowWidgets[first] is keep and len(win.rowWidgets)==3
c.accept(rows);win.syncMixer();assert win.rowWidgets[first] is keep
win.go('library');events()
assert not any('Общая форма углов' in b.toolTip() for b in win.body.findChildren(QPushButton))
win.go('look');events()
labels=[v.text() for v in win.body.findChildren(QLabel)]
assert 'Форма иконок приложений' in labels and 'Форма значка DialMix' in labels
win.appShape=142;win.shapeDraft=0
click('Перечитать CSS');click('Сменить тему');click('Применить')
assert Core().conf['shapes']=={'logo':0,'all':142,first:122}
win.go('home');events()
assert not any('Сигнал' in b.text() for b in win.body.findChildren(QLabel))
for i in range(1000):win.send('volume',i%101)
assert len(win.pending)==1 and win.pending[0][-1]==999%101
win.pending.clear()
for i in range(1000):win.send('volume','+2')
assert len(win.pending)==1 and win.pending[0][-1]=='+100'
win.pending.clear()
win.shutdown();win.shutdown()
print('Damaged CSS and image, row reuse, independent shapes, theme reload and 2000 slider/dial requests OK')
tool=root/'pactl'
tool.write_text("""#!/bin/sh
printf "Event 'change' on client #10\\n"
sleep .1
printf "Event 'change' on sink-input #5\\n"
exec sleep 20
""")
tool.chmod(0o755)
watch=audio.AudioWatch()
watch.start('pulse',time.monotonic())
child=watch.child
assert select.select([child.stdout],[],[],2)[0] and not watch.changed()
assert select.select([child.stdout],[],[],2)[0] and watch.changed()
watch.close();assert child.poll() is not None and child.stdout.closed
tool.write_text('#!/bin/sh\nexit 1\n')
watch.start('pulse',time.monotonic()+16)
assert select.select([watch.child.stdout],[],[],2)[0]
assert watch.changed() and not watch.child and watch.interval()<1
assert watch.error
print('Subscription filtering, disconnect, fallback and child cleanup OK')
workers=[subprocess.Popen([src/'dialmix','pause'],stdout=subprocess.PIPE,stderr=subprocess.PIPE) for _ in range(8)]
for p in workers:
    stdout,stderr=p.communicate(timeout=10)
    assert p.returncode==0,stderr
assert not Core().conf['paused'] and Core().conf['shapes'][first]==122
print('Eight concurrent CLI changes and saved overrides OK')
