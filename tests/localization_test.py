"""Language detection, data compatibility, terminal and in-place Qt retranslation."""
import fcntl,json,os,pty,re,struct,subprocess,sys,tempfile,termios,time
from pathlib import Path
from unittest.mock import patch
ROOT=Path(__file__).resolve().parents[1]
src=ROOT/'linux'
temp=tempfile.TemporaryDirectory()
work=Path(temp.name)
for k in ('XDG_RUNTIME_DIR','XDG_CONFIG_HOME','XDG_DATA_HOME','HOME'):os.environ[k]=str(work)
for k in ('LC_ALL','LANGUAGE','DISPLAY','WAYLAND_DISPLAY'):os.environ.pop(k,None)
os.environ.update(QT_QPA_PLATFORM='offscreen',DIALMIX_BACKEND='pulse',LANG='C.UTF-8',LC_MESSAGES='en_US.UTF-8',
                  PATH=str(work)+':'+os.environ['PATH'])
sys.path[:0]=[str(src),str(ROOT/'build')]
import i18n,locales
from core import FILE,Core
from i18n import tr
record={'index':1,'properties':{'application.name':'Settings & '+'Extra Long Name '*9,
 'application.id':'testing','application.process.binary':'demo.exe'},'volume':{'mono':{'value':32768}}}
mock=work/'pactl'
mock.write_text('#!/bin/sh\nif [ "$1" = subscribe ]; then exec sleep 15; fi\necho \''+json.dumps([record])+"'\n")
mock.chmod(0o755)
def cli(*args,code=0,locale='en_US.UTF-8'):
    p=subprocess.run([src/'dialmix',*args],capture_output=True,encoding='utf8',timeout=6,
                     env={**os.environ,'LC_MESSAGES':locale})
    assert p.returncode==code,(args,p.returncode,p.stdout,p.stderr)
    return (p.stderr if code else p.stdout).strip()
def terminal():
    for locale,expected in [('ru_RU.UTF-8','ru'),('en_US.UTF-8','en'),('de_DE.UTF-8','en')]:
        FILE.unlink(missing_ok=True)
        assert cli('language',locale=locale)==expected and cli('language')==expected
    old=dict(name='Настройки & Custom',keys={'pause':'Ctrl+P'},shapes={'logo':1},dark=True,manual=True,
             step=8,stockLight=True,size={'windowwidth':521},unknown={'x':7})
    FILE.write_text(json.dumps(old))
    assert cli('language')=='ru'
    assert cli('language','en')=='en'
    state=json.loads(FILE.read_text())
    assert all(state[k]==v for k,v in old.items())
    assert cli('--lang','ru','language')=='ru' and cli('language')=='en'
    assert cli('language','de',code=2)==i18n.catalog('en')['language_bad']
    assert cli('--lang','ru','step','14',code=2)==i18n.catalog('ru')['step_range']
    assert cli('step','0',code=2)==i18n.catalog('en')['step_range']
    for code in ('ru','en'):
        assert i18n.catalog(code)['cli_usage'] in cli('--lang',code,'help')
        assert i18n.catalog(code)['application'] in cli('--human','status','--lang',code)
        assert 'Settings &' in cli('--human','list','--lang',code)
        assert json.loads(cli('--lang',code,'language','--json'))==dict(language=code)
        assert i18n.catalog(code)['unknown_command']==cli('--lang',code,'xyz',code=2)
    for cmd in ('list','status','keys'):
        for extra in ([],['--json']):
            assert cli('--lang','en',cmd,*extra)==cli('--lang','ru',cmd,*extra)
    assert cli('language')=='en'
    # Preserve the old ID and JSON name even for an anonymous stream.
    desc=mock.read_text()
    mock.write_text(desc.replace(json.dumps([record]),json.dumps([dict(record,properties={})])))
    raw=cli('--lang','ru','--json','list')
    assert raw==cli('--lang','en','--json','list') and json.loads(raw)[0]['name']=='Stream 1'
    assert 'Поток 1' in cli('--lang','ru','--human','list')
    mock.write_text(desc)
    master,slave=pty.openpty()
    fcntl.ioctl(slave,termios.TIOCSWINSZ,struct.pack('HHHH',25,100,0,0))
    p=subprocess.Popen([src/'dialmix'],stdin=slave,stdout=slave,stderr=slave,env={**os.environ,'TERM':'xterm-256color'})
    try:
        time.sleep(.35)
        for key in (b's',b'l',b'q'):os.write(master,key);time.sleep(.16)
        p.wait(timeout=5)
        buf=os.read(master,65536).decode('utf8','replace')
        assert p.returncode==0 and 'Language' in buf and 'Язык' in buf,buf[-1300:]
        assert cli('language')=='ru'
    finally:
        if p.poll() is None:p.kill();p.wait()
        os.close(slave);os.close(master)
    print('Migration, detection, temporary language, CLI formats/errors and live terminal switch OK')
def dictionaries():
    i18n.activate('ru')
    for n,ending in [(0,'приложений'),(1,'приложение'),(2,'приложения'),(11,'приложений'),(22,'приложения'),(113,'приложений')]:
        assert tr('app_count',count=n)==str(n)+' '+ending
    table=i18n.catalog('ru')
    old=table.pop('settings')
    i18n.simple.cache_clear()
    assert tr('settings')=='Settings'
    table['settings']=old;i18n.simple.cache_clear()
    assert tr('settings')=='Настройки' and 'Ctrl+P' in tr('key_conflict',key='Ctrl+P')
    i18n.activate('en')
    assert tr('app_count',count=1)=='1 app' and tr('app_count',count=3)=='3 apps'
    folder=work/'locales';folder.mkdir()
    (folder/'en.json').write_bytes((ROOT/'locales/en.json').read_bytes())
    for bad in [dict(table,typo='x'),{k:v for k,v in table.items() if k!='open'},dict(table,key_conflict='x'),dict(table,apply='')]:
        (folder/'ru.json').write_text(json.dumps(bad))
        try:locales.read(folder)
        except ValueError:pass
        else:raise AssertionError('Undetected malformed catalog')
    try:locales.unique([('a','1'),('a','2')])
    except ValueError:pass
    else:raise AssertionError('Undetected duplicate')
    print('Catalog parity, duplicate, placeholders, empty entries, plural rules and fallback OK')
def screens():
    from gui import QApplication,App,QSystemTrayIcon,QWidget,QLabel,QLineEdit,QPushButton,QComboBox,Qt,QEvent,QTimer,QKeySequenceEdit
    QApplication.setAttribute(Qt.AA_EnableHighDpiScaling)
    app=QApplication([])
    c=Core();c.scan();c.select(c.rows[0]);c.change(language='en',manual=True,keys={'pause':'Ctrl+P'})
    with patch.object(QSystemTrayIcon,'isSystemTrayAvailable',return_value=True):
        win=App(c)
    win.clock.stop();win.wake.stop();win.show()
    def events():
        for _ in range(3):app.processEvents()
    win.go('general');events()
    body=win.body
    win.tell(tr('bad_image'))
    for code in ['ru','en']:
        win.langChoice.setCurrentIndex(i18n.languages.index(code));events()
        assert Core().conf['language']==code and win.body is body and win.localeCode==code
        assert win.banner.text()==tr('bad_image')
        assert tr('general') in [a.text() for a in win.body.findChildren(QLabel)]
        assert [x.text() for x in win.menu.actions() if not x.isSeparator()]==[tr(k) for k in ('open','pause_resume','settings','exit')]
    win.banner.hide();win.statusUntil=0
    win.go('look');events()
    field=next(x for x in win.body.findChildren(QLineEdit) if x.text()=='DialMix')
    field.setText('Settings & unsaved');win.sizes['windowwidth']=567
    assert cli('language','ru')=='ru'
    c.reload();win.syncLanguage();events()
    assert field.text()=='Settings & unsaved' and win.sizes['windowwidth']==567 and win.localeCode=='ru'
    assert tr('appearance') in [a.text() for a in win.body.findChildren(QLabel)]
    for images in (False,True):
        observed=[]
        def check_dialog():
            dlg=win.fileDialog
            for code in ('en','ru'):
                c.change(language=code);win.syncLanguage();events()
                observed.append((dlg.windowTitle(),dlg.nameFilters()))
            dlg.reject()
        QTimer.singleShot(20,check_dialog)
        assert not win.pickFile(images)
        for (title,filters),code in zip(observed,('en','ru')):
            table=i18n.catalog(code)
            assert title==table['image' if images else 'select_executable']
            if images:assert table['image_filter'] in filters
    win.go('home')
    shots=os.environ.get('DM_SCREEN_DIR')
    pages=['home','settings','mixer','general','look','windows','keys','library','confirm','picture']
    total=0
    for dark in (False,True):
        for w,h in ((352,348),(468,464),(800,680)):
            c.change(dark=dark,size={'windowwidth':w,'windowheight':h})
            win.applySkin()
            for page in pages:
                win.pictureKey=c.rows[0]
                win.go('look' if page=='windows' else page)
                if page=='windows':next(b for b in win.body.findChildren(QPushButton) if b.text()==tr('windows')).click()
                events()
                body=win.body
                for code in ['en','ru']:
                    c.change(language=code);win.syncLanguage();events()
                    assert win.body is body and win.localeCode==code
                    for a in body.findChildren(QWidget):
                        if not a.isVisibleTo(body):continue
                        if isinstance(a,QLabel) and hasattr(a,'dmText') and not a.wordWrap() and a.fontMetrics().horizontalAdvance(a.text())>a.width():
                            raise AssertionError((page,w,code,a.width(),a.text()))
                        if isinstance(a,QComboBox) and hasattr(a,'dmItems'):
                            for t in a.dmItems:
                                if not isinstance(t,i18n.Text) and a.objectName()!="language":continue
                                assert a.fontMetrics().horizontalAdvance(t)+28<=a.width(),(page,w,code,a.width(),t)
                        if hasattr(a,'dmText'):assert a.text()==a.dmText.resolve(),(page,a.text())
                        if hasattr(a,'dmTip'):assert a.toolTip()==a.dmTip.resolve(),(page,a.toolTip())
                        if isinstance(a,QLineEdit) and a.property('dmPlaceholder'):
                            assert a.placeholderText()==tr(a.property('dmPlaceholder'))
                        if isinstance(a,QKeySequenceEdit):assert a.findChild(QLineEdit).placeholderText()==tr('press_keys')
                        if isinstance(a,QLineEdit) and code=='en':assert not re.search('[а-яА-ЯёЁ]',a.placeholderText()),(page,a.placeholderText())
                        if hasattr(a,'dmItems'):
                            for j,text in enumerate(a.dmItems):
                                if isinstance(text,i18n.Text):assert a.itemText(j)==text.resolve()
                        if isinstance(a,QComboBox):
                            assert a.width()>48,(page,code,a.width(),a.currentText(),w)
                            if a is getattr(win,'langChoice',None):assert a.geometry().right()<a.parentWidget().width()
                        if code=='en' and isinstance(a,(QLabel,QPushButton,QLineEdit)):
                            assert not re.search('[а-яА-ЯёЁ]',a.text()+' '+a.toolTip()),(page,a.text(),a.toolTip())
                    if page=='mixer':assert win.panels[0].button.text()==record['properties']['application.name'].strip()
                    shot=win.grab()
                    assert not shot.isNull()
                    if shots and os.environ['QT_SCALE_FACTOR']=='1':
                        shot.save(str(Path(shots)/f'{page}-{code}-{w}-{int(dark)}.png'))
                    total+=1
                QApplication.sendPostedEvents(None,QEvent.DeferredDelete)
    win.go('mixer');c.accept([]);win.syncMixer()
    c.change(language='en');win.syncLanguage();events()
    assert win.emptyPanel.findChild(QLabel).text()==tr('no_streams')
    win.go('home');c.change(target='');win.showPopup();c.change(language='ru');win.syncLanguage();events()
    assert win.pop.name.text()==tr('application') and win.appName.text()==tr('choose_app')
    win.shutdown()
    print(total,'Qt renders OK at scale',os.environ['QT_SCALE_FACTOR'],'including open pages, tray menu, OSD and draft state')
if __name__=='__main__':
    if '--screens' in sys.argv:screens()
    else:
        dictionaries()
        terminal()
        for scale in ('1','1.5','2'):
            subprocess.run([sys.executable,__file__,'--screens'],env={**os.environ,'QT_SCALE_FACTOR':scale},check=True,timeout=60)
