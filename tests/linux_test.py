import os
os.environ.pop('LC_ALL',None)
os.environ['LC_MESSAGES']='ru_RU.UTF-8'
import os,tempfile,sys,json,subprocess,time,pty,fcntl,struct,termios
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
src=ROOT/'linux'
temp=tempfile.TemporaryDirectory()
work=Path(temp.name)
for k in ('XDG_RUNTIME_DIR','XDG_CONFIG_HOME','XDG_DATA_HOME'):os.environ[k]=str(work)
os.environ['QT_QPA_PLATFORM']='offscreen'
sys.path.insert(0,str(src))
from core import Core
def props(i):
    name=['Яндекс Музыка','Browser','Steam','Player','Discord','Telegram'][i%6]
    if i>=6:name+=' '+str(i)
    return {'application.name':name,'application.id':str(i),'application.process.binary':name.lower(),'application.process.id':str(101+i)}
def pulse(i,j):
    return {'index':j,'properties':props(i),'volume':{'front-left':{'value':32768},'front-right':{'value':32768}},'mute':False,'corked':False}
streams=[pulse(i,i) for i in range(16)]+[pulse(0,40)]
data=work/'streams';data.write_text(json.dumps(streams))
tool=work/'mock'
tool.write_text('''#!/usr/bin/env python3
from pathlib import Path
import json,sys
data=Path(__file__).parent/'streams'
streams=json.loads(data.read_text())
cmd=Path(sys.argv[0]).name;args=sys.argv[1:]
if cmd=='pactl' and 'list' in args:print(json.dumps(streams))
elif cmd=='pw-dump':print(json.dumps([{'id':s['index'],'info':{'state':'running','props':dict(s['properties'],**{'media.class':'Stream/Output/Audio'})}} for s in streams]+[{'id':99,'info':{'props':{'media.class':'Audio/Sink'}}}]))
else:
    s=next(s for s in streams if s['index']==int(args[1]))
    if args[0]=='get-volume':print('Volume:',max(v['value'] for v in s['volume'].values())/65536,'[MUTED]' if s['mute'] else '')
    elif 'volume' in args[0]:
        assert args[0] in ('set-volume','set-sink-input-volume')
        for v in s['volume'].values():v['value']=round(float(args[2][:-1])*655.36)
    else:
        assert args[0] in ('set-mute','set-sink-input-mute')
        s['mute']=bool(int(args[2]))
    data.write_text(json.dumps(streams))
''');tool.chmod(0o755)
for name in ['pactl','pw-dump','wpctl']:(work/name).symlink_to(tool)
os.environ['PATH']=str(work)+':/usr/bin:/bin'
def cli(*args,code=0):
    p=subprocess.run([src/'dialmix','--json',*args],capture_output=True,encoding='utf8')
    assert p.returncode==code,(args,p.stderr,p.stdout)
    if not code and p.stdout:return json.loads(p.stdout)
rows=cli('list')
assert len(rows)==16 and rows[0]['streams']==2
cli('select','Яндекс Музыка');cli('volume','45')
assert cli('volume','+5')['volume']==50
assert cli('volume','-4')['volume']==46
cli('mute');assert not cli('toggle-mute')['muted']
cli('unmute');cli('volume','-100');assert cli('status')['volume']==0
cli('volume','+100');assert cli('status')['volume']==100
cli('volume','101',code=2);cli('select','absent',code=3)
cli('volume','52');assert cli('select',rows[1]['id'])['volume']==50
assert cli('select',rows[0]['id'])['volume']==52
cli('pause');cli('up',code=5);cli('pause')
cli('order','manual');cli('move',rows[14]['id'],'3');assert cli('list')[2]['id']==rows[14]['id']
cli('bind','pause','Ctrl+P');cli('bind','Steam','Ctrl+P',code=5);cli('bind','Steam','F8');cli('unbind','Steam')
cli('bind','Steam','F8')
os.environ['DIALMIX_BACKEND']='pipewire'
data.write_text(json.dumps([streams[0],streams[1],streams[-1]]))
cli('volume','61');cli('mute')
state=json.loads(data.read_text());assert all(state[i]['mute'] and round(state[i]['volume']['front-left']['value']/655.36)==61 for i in (0,2)) and not state[1]['mute']
os.environ['DIALMIX_BACKEND']='pulse'
data.write_text(json.dumps(streams))
c=Core();c.scan();assert c.rows[2]==rows[14]['id'][1:]
c.foreground(103);c.change(manual=False);assert c.rows[0]==rows[2]['id'][1:]
c.change(manual=True);assert c.rows[2]==rows[14]['id'][1:]
master,slave=pty.openpty()
fcntl.ioctl(slave,termios.TIOCSWINSZ,struct.pack('HHHH',25,90,0,0))
p=subprocess.Popen([src/'dialmix'],stdin=slave,stdout=slave,stderr=slave,env={**os.environ,'TERM':'xterm-256color'})
time.sleep(.35)
for b in (b's',b's',b'h',b'h',b'p',b'p',b'q'):os.write(master,b);time.sleep(.08)
p.wait(timeout=5)
os.close(slave);buf=os.read(master,65536);os.close(master)
assert p.returncode==0 and b'DialMix' in buf,buf[:600]
print('CLI, TUI, PulseAudio and PipeWire command contracts OK')
from gui import *
app=QApplication([]);win=App(c);win.clock.stop();win.show();app.processEvents()
for dark in [False,True]:
    c.change(dark=dark);win.applySkin()
    for page in ['home','settings','mixer','general','look','keys','library','confirm','picture']:
        win.pictureKey=c.rows[0];win.go(page);app.processEvents();win.refreshHome();app.processEvents()
        if page=='mixer':
            box=win.findChildren(Position)[0];box.setFocus();box.setText('12');win.setFocus();app.processEvents();app.processEvents()
        if page=='look':win.showPopup();app.processEvents()
        win.grab().save('/tmp/dm-'+page+str(int(dark))+'.png')
win.go('home');app.processEvents();win.showPopup()
win.vol.anim.stop();win.pending.clear();win.vol.reflect(68)
for _ in range(15):app.processEvents();time.sleep(.014)
assert not win.pending,win.pending
win.stepVolume(1);win.stepVolume(1);win.send('toggle-mute')
assert len(win.pending)==2 and win.pending[0][2]=='+4'
win.pending.clear()
win.c.change(shapes={'logo':1});win.applySkin()
win.go('look');app.processEvents();win.appShape=126;win.persistIcon('logo');assert c.conf['shapes']['all']==126
print('Qt screens and event processing OK')

from PyQt5.QtTest import QTest
def click_tip(tip):
    btn=next(b for b in win.body.findChildren(QPushButton) if b.toolTip()==tip)
    btn.click();app.processEvents()
def events():
    for _ in range(4):app.processEvents();time.sleep(.012)
win.pop.hide();app.setActiveWindow(win);events()
win.go('mixer');events()
selected=c.conf['target']
key=c.rows[0];edit=win.body.findChildren(Position)[0];edit.setFocus();events()
QTest.keyClicks(edit,'12')
assert c.rows[0]==key and edit.text()=='12'
QTest.mouseClick(win.body,Qt.LeftButton,pos=QPoint(210,24));events()
assert c.rows[11]==key and c.conf['target']==selected and win.scroll.verticalScrollBar().value()>0
edit=win.panels[11].number;edit.setFocus();events()
QTest.keyClicks(edit,'5');QTest.keyClick(edit,Qt.Key_Escape);events()
assert c.rows[11]==key and edit.text()=='12'
edit.setFocus();events();edit.setText('0');edit.clearFocus();events()
assert c.rows[11]==key and edit.text()=='12'
win.scroll.verticalScrollBar().setValue(0);events()
first=c.rows[0];win.dragStart(first,win.panels[0].mapToGlobal(QPoint(2,15)))
win.dragPoint=win.panels[3].mapToGlobal(QPoint(2,18))
win.dragTick();win.dragEnd();events()
assert c.rows[3]==first and c.conf['target']==selected
assert Core().conf['order'][3]==first
c.change(manual=False);win.go('mixer');events()
assert not win.body.findChildren(Position)
click_tip('Steam')
assert win.page=='home' and c.conf['apps'][c.conf['target']]['name']=='Steam'
win.go('library');click_tip('Сбросить все иконки приложений');click_tip('Закрыть')
assert win.page=='library'
win.go('confirm');click_tip('Отмена');assert win.page=='library'
win.go('look');events();name=win.body.findChild(QLineEdit);name.setText('Новый микшер')
click_tip('Сменить тему');events()
assert win.body.findChild(QLineEdit).text()=='Новый микшер'
click_tip('Стандартная тема без изменения CSS');click_tip('Перечитать CSS');click_tip('Применить')
assert c.conf['name']=='Новый микшер'
win.go('general');checkBoxes=win.body.findChildren(QCheckBox)
checkBoxes[-1].click();assert AUTO.exists();checkBoxes[-1].click();assert not AUTO.exists()
win.go('keys');events()
seq=win.body.findChild(QKeySequenceEdit)
seq.setKeySequence(QKeySequence('Alt+P'));click_tip('Сохранить сочетание')
assert c.conf['keys']['pause']=='Alt+P'
win.ctrl.fire('pause');assert c.conf['paused'];win.ctrl.fire('pause');assert not c.conf['paused']
r=QImage(160,160,QImage.Format_ARGB32);r.fill(QColor('red'))
test=render_icon(r,1,160).pixmap(160,160).toImage()
assert test.pixelColor(0,0).alpha()==0 and test.pixelColor(80,80).alpha()==255 and r.pixelColor(0,0).alpha()==255
assert render_icon(r,100,160).pixmap(160,160).toImage().pixelColor(0,0).alpha()==255
print('Qt focus, drag, persistence, shortcuts, activation, autostart file and masks OK')
win.shutdown()
