#!/usr/bin/env python3
import i18n
from i18n import tr
import sys,os,time,signal
from collections import deque
from concurrent.futures import ThreadPoolExecutor
from ui import *
from core import Core,Failure,RUNTIME,load_profile,display_name
from desktop import Controls,focus_pid
from audio import AudioWatch
AUTO=CONFIG.parent/'autostart'/'dialmix.desktop'

class FitLabel(QLabel):
    def paintEvent(self,event):
        if self.wordWrap() or self.fontMetrics().horizontalAdvance(self.text())<=self.contentsRect().width():
            super().paintEvent(event)
            return
        painter=QPainter(self)
        rect=self.contentsRect()
        painter.setFont(self.font())
        painter.setPen(self.palette().color(QPalette.WindowText))
        painter.drawText(rect,int(self.alignment())|Qt.TextSingleLine,
                         self.fontMetrics().elidedText(self.text(),Qt.ElideRight,rect.width()))
    def event(self,e):
        if e.type()==QEvent.ToolTip and not self.wordWrap() and self.fontMetrics().horizontalAdvance(self.text())>self.width():
            QToolTip.showText(e.globalPos(),Qt.convertFromPlainText(self.text()) if hasattr(Qt,'convertFromPlainText') else self.text(),self)
            return True
        return super().event(e)

class AppChoice(QComboBox):
    def paintEvent(self,event):
        opt=QStyleOptionComboBox()
        self.initStyleOption(opt)
        area=self.style().subControlRect(QStyle.CC_ComboBox,opt,QStyle.SC_ComboBoxEditField,self)
        opt.currentText=self.fontMetrics().elidedText(opt.currentText,Qt.ElideRight,max(0,area.width()-4))
        painter=QStylePainter(self)
        painter.drawComplexControl(QStyle.CC_ComboBox,opt)
        painter.drawControl(QStyle.CE_ComboBoxLabel,opt)
    def event(self,e):
        if e.type()==QEvent.ToolTip:
            QToolTip.showText(e.globalPos(),self.currentText(),self)
            return True
        return super().event(e)

class RowButton(QPushButton):
    def paintEvent(self,event):
        if self.objectName()!='row' and '&' not in self.text():
            super().paintEvent(event)
            return
        opt=QStyleOptionButton()
        self.initStyleOption(opt)
        room=max(1,self.width()-(self.iconSize().width()+8 if not self.icon().isNull() else 0)-26)
        opt.text=self.fontMetrics().elidedText(self.text(),Qt.ElideRight,room).replace('&','&&')
        painter=QStylePainter(self)
        painter.drawControl(QStyle.CE_PushButton,opt)

def translated(widget,attr,text):
    if isinstance(text,i18n.Text):setattr(widget,attr,text)

def placeholder(field,text):
    field.setPlaceholderText(text)
    field.setProperty('dmPlaceholder',text.key)

def label(text='',style='',center=False):
    a=FitLabel(text);a.setObjectName(style);a.setTextFormat(Qt.PlainText)
    translated(a,'dmText',text)
    if (style=='small' or center) and isinstance(text,i18n.Text):a.setWordWrap(True)
    a.setMinimumWidth(0);a.setSizePolicy(QSizePolicy.Ignored,QSizePolicy.Preferred)
    if center:a.setAlignment(Qt.AlignCenter)
    return a
def iconLabel(ic,size):
    a=QLabel();a.setPixmap(ic.pixmap(size,size));a.setFixedSize(size,size);return a
def add(layout,*items):
    for i in items:
        if i is None:layout.addStretch()
        elif isinstance(i,int):layout.addSpacing(i)
        elif isinstance(i,QLayout):layout.addLayout(i)
        elif isinstance(i,tuple):layout.addWidget(*i)
        else:layout.addWidget(i)
    return layout
def row(*items):
    l=QHBoxLayout();l.setSpacing(8);return add(l,*items)
def card(*items):
    f=QFrame();f.setObjectName('card');v=QVBoxLayout(f);v.setContentsMargins(14,11,14,11);v.setSpacing(7)
    add(v,*items);return f
def writeImage(path,img):
    buf=QBuffer();buf.open(QIODevice.WriteOnly)
    if not img.save(buf,'PNG'):raise Failure(tr('image_write'))
    atomic(path,bytes(buf.data()))
def selector(names,index,fn):
    widget=QComboBox();widget.dmItems=names;widget.setMinimumWidth(0);widget.setSizePolicy(QSizePolicy.Ignored,QSizePolicy.Fixed);widget.addItems(names);widget.setCurrentIndex(index)
    widget.currentIndexChanged.connect(fn);return widget
def check(text,current,fn):
    box=QCheckBox(text);translated(box,"dmText",text);box.setChecked(current);box.toggled.connect(fn);box.setMinimumHeight(28);return box

class App(Surface):
    finished=pyqtSignal()

    def __init__(self,core):
        super().__init__()
        QPixmapCache.setCacheLimit(min(QPixmapCache.cacheLimit(),2048))
        self.c=core
        i18n.activate(core.conf['language'])
        self.localeCode=i18n.current
        self.qtLanguage=None
        self.qtCatalogs={}
        self.fileDialog=None
        self.translateQt()
        self.ctrl=Controls(core,True);self.ctrl.on_volume=self.signalVolume
        self.pop=Surface(True);self.popTimer=QTimer(self,singleShot=True);self.popTimer.timeout.connect(self.pop.hide)
        self.pool=ThreadPoolExecutor(1);self.future=None;self.error='';self.pending=deque();self.sending=None
        self.eventDeadline=0
        self.scanAt=0;self.page='';self.drag=None;self.keyBack='settings'
        self.watch=AudioWatch();self.notify=None;self.keyNotify=None
        self.focusJob=None;self.closing=False;self.osdPending=False
        self.ctrl.focus_request=self.requestFocus
        self.ctrl.on_step=self.knob
        self.finished.connect(self.finishedJob,Qt.QueuedConnection)
        self.wake=QTimer(self,singleShot=True)
        self.wake.timeout.connect(self.finishedJob)
        self.statusUntil=0;self.skin=None;self.lastApp=None;self.homeState=None
        self.dragTimer=QTimer(self);self.dragTimer.timeout.connect(self.dragTick)
        self.tray=None
        if QSystemTrayIcon.isSystemTrayAvailable():
            self.tray=QSystemTrayIcon(self);self.menu=QMenu()
            self.menu.addAction(tr('open'),self.openMain);self.menu.addAction(tr('pause_resume'),self.pause)
            self.menu.addAction(tr('settings'),lambda:self.go('settings'));self.menu.addSeparator()
            self.menu.addAction(tr('exit'),QApplication.quit)
            self.tray.setContextMenu(self.menu);self.tray.activated.connect(self.trayClick)
        self.base=QVBoxLayout(self);self.base.setContentsMargins(16,12,16,12);self.base.setSpacing(6)
        self.banner=label('','small',True);self.banner.dmNotice=None;self.banner.setWordWrap(True);self.banner.hide()
        self.body=None
        self.applySkin();self.go('home')
        if self.tray:self.tray.show()
        self.clock=QTimer(self);self.clock.timeout.connect(self.tick);self.clock.start(220);self.wake.start(0)
        QApplication.instance().aboutToQuit.connect(self.shutdown)
        QApplication.instance().installEventFilter(self)
    def translateQt(self):
        app=QApplication.instance()
        if self.qtLanguage:app.removeTranslator(self.qtLanguage)
        if self.localeCode!='en' and self.localeCode not in self.qtCatalogs:
            translator=QTranslator(self)
            loaded=translator.load('qtbase_'+self.localeCode,QLibraryInfo.location(QLibraryInfo.TranslationsPath))
            self.qtCatalogs[self.localeCode]=translator if loaded else None
            if not loaded:translator.deleteLater()
        self.qtLanguage=self.qtCatalogs.get(self.localeCode)
        if self.qtLanguage:app.installTranslator(self.qtLanguage)
        QLocale.setDefault(QLocale(self.localeCode))

    def changeLanguage(self,index):
        code=i18n.languages[index]
        try:self.c.change(language=code)
        except (OSError,Failure):
            with QSignalBlocker(self.langChoice):self.langChoice.setCurrentIndex(i18n.languages.index(self.localeCode))
            self.tell(tr('language_fail'))
            return
        self.syncLanguage()

    def syncLanguage(self):
        code=self.c.conf['language']
        if code==self.localeCode:return
        i18n.activate(code)
        if self.localeCode==i18n.current:return
        self.localeCode=i18n.current
        self.setUpdatesEnabled(False)
        try:
            self.translateQt()
            if self.fileDialog:self.translateDialog()
            for item in self.body.findChildren(QWidget):
                if hasattr(item,'dmText'):item.setText(item.dmText.resolve())
                if hasattr(item,'dmTip'):
                    tip=item.dmTip.resolve()
                    item.setToolTip(tip)
                    item.setAccessibleName(tip)
                if isinstance(item,QLineEdit) and item.property('dmPlaceholder'):
                    item.setPlaceholderText(tr(item.property('dmPlaceholder')))
                if hasattr(item,'dmItems'):
                    with QSignalBlocker(item):
                        for n,text in enumerate(item.dmItems):
                            if isinstance(text,i18n.Text):item.setItemText(n,text.resolve())
                if hasattr(item,'dmFormat'):item.setText(item.dmFormat())
            if self.page=='general':
                with QSignalBlocker(self.langChoice):
                    self.langChoice.setCurrentIndex(i18n.languages.index(self.localeCode))
                self.langChoice.setAccessibleName(tr('language'))
            if self.tray:
                for action,name in zip(self.menu.actions(),[tr('open'),tr('pause_resume'),tr('settings'),'',tr('exit')]):
                    if name:action.setText(name)
            for owner,attr in ((self,'error'),(self.ctrl,'warning'),(self.ctrl,'focus_warning'),(self.watch,'error')):
                text=getattr(owner,attr)
                setattr(owner,attr,text.resolve() if isinstance(text,i18n.Text) else '')
            if self.statusUntil>time.monotonic() and isinstance(self.banner.dmNotice,i18n.Text):
                self.banner.setText(self.banner.dmNotice.resolve())
            else:
                self.banner.clear();self.banner.hide();self.statusUntil=0
            if self.skin.warning:self.skin.warning=tr('css_fallback')+' · '+self.skin.file.name
            self.homeState=None
            self.refreshHome()
            if self.pop.isVisible():self.showPopup()
            self.requestScan()
        finally:self.setUpdatesEnabled(True)

    def eventFilter(self,obj,ev):
        if ev.type()==QEvent.MouseButtonPress:
            focus=QApplication.focusWidget()
            if isinstance(focus,Position) and obj is not focus:focus.clearFocus()
        return False
    def ico(self,name):
        return glyph(name,self.skin.get('button','color'),min(4,max(1,self.skin.dim('button','--stroke',2))))
    def button(self,name,tip,fn,n=38,text=''):
        b=RowButton(text)
        translated(b,'dmText',text)
        translated(b,'dmTip',tip)
        b.setToolTip(tip);b.setAccessibleName(tip);b.setCursor(Qt.PointingHandCursor)
        if name:b.setIcon(self.ico(name));b.setIconSize(QSize(min(22,n-10),min(22,n-10)))
        if not text:b.setFixedSize(n,n)
        else:b.setMinimumHeight(n);b.setMinimumWidth(0);b.setSizePolicy(QSizePolicy.Ignored,QSizePolicy.Fixed);b.setObjectName('primary')
        b.clicked.connect(lambda:self.safe(fn));return b
    def safe(self,fn):
        try:return fn()
        except (Failure,OSError,ValueError) as e:self.tell(i18n.readable(e))
    def tell(self,text):
        self.statusUntil=time.monotonic()+3;self.banner.dmNotice=text;self.banner.setText(text);self.banner.show()
    def icon(self,key):
        data=self.c.conf['apps'].get(key,{})
        shapes=self.c.conf['shapes'];mode=shapes.get(key,0 if key=='logo' else shapes.get('all',0))
        return cached_icon(key,data.get('icon',''),data.get('binary',''),mode)
    def dimensions(self,conf=None):
        dims=self.c.conf['size'] if conf is None else conf
        def size(p,key,lo,hi):return max(lo,min(hi,dims.get(p+key,self.skin.dim(p,key,lo))))
        return [size('window','width',352,950),size('window','height',348,920),size('window','border-radius',0,50),
                size('popup','width',170,700),size('popup','height',48,210),size('popup','border-radius',0,70)]
    def resizeFrom(self,dims):
        w,h,self.r,pw,ph,self.pop.r=self.dimensions(dims)
        area=(self.screen() or QApplication.primaryScreen()).availableGeometry()
        self.resize(min(w,area.width()),min(h,area.height()));self.pop.resize(pw,ph)
        self.update();self.pop.update()
    def applySkin(self):
        conf=self.c.conf;self.skin=Skin(conf['dark'],conf['stockDark' if conf['dark'] else 'stockLight']);qss=self.skin.qss()
        if self.styleSheet()!=qss:
            self.setStyleSheet(qss)
            self.pop.setStyleSheet(qss+'QLabel, QLabel#small { color:'+self.skin.get('popup','color')+';font-size:12px;}')
        self.bg=self.skin.get('window');self.pop.bg=self.skin.get('popup')
        self.setWindowOpacity(self.skin.opacity('window'));self.pop.setWindowOpacity(self.skin.opacity('popup'))
        self.resizeFrom(conf['size']);self.setWindowTitle(conf['name']);self.setWindowIcon(self.icon('logo'))
        if self.tray:self.tray.setIcon(self.windowIcon());self.tray.setToolTip(conf['name'])
    def trayClick(self,why):
        if why==QSystemTrayIcon.Trigger:self.openMain()
    def openMain(self):
        self.showNormal();self.raise_();self.activateWindow();self.requestScan()
    def closeEvent(self,ev):
        if self.page=='confirm':ev.ignore();self.go('library');return
        if self.tray:
            ev.ignore();self.go('home');self.hide()
        else:QApplication.quit()
    def shutdown(self):
        if self.closing:return
        self.closing=True
        for timer in (self.clock,self.wake,self.dragTimer,self.popTimer):timer.stop()
        QApplication.instance().removeEventFilter(self)
        for notifier in (self.notify,self.keyNotify):
            if notifier:notifier.setEnabled(False)
        self.watch.close()
        self.ctrl.close()
        self.pool.shutdown(wait=True,cancel_futures=True)
        if self.qtLanguage:QApplication.instance().removeTranslator(self.qtLanguage)
        if self.tray:self.tray.hide()
    def pause(self):
        self.c.pause();self.refreshHome()
    def send(self,cmd,v=None):
        item=(self.c.conf['target'],cmd,v)
        if not self.wake.isActive() or self.wake.remainingTime()>8:self.wake.start(8)
        if self.pending and self.pending[-1][:2]==item[:2] and cmd=='volume':
            previous=self.pending[-1][2]
            if isinstance(v,int):
                self.pending[-1]=item
                return
            if isinstance(previous,str) and previous[0]==v[0]:
                total=max(-100,min(100,int(previous)+int(v)))
                self.pending[-1]=(item[0],cmd,f'{total:+d}')
                return
        self.pending.append(item)
    def knob(self,delta):
        self.osdPending=True
        self.send('volume',delta)

    def requestFocus(self):
        if self.focusJob is None:
            self.focusJob=self.pool.submit(focus_pid)
        elif self.focusJob.done():
            job=self.focusJob
            self.focusJob=None
            self.ctrl.accept_focus(job.result())

    def onAudioEvent(self):
        if self.watch.changed():
            if not self.watch.child and self.notify:
                self.notify.setEnabled(False)
                self.notify.deleteLater()
                self.notify=None
            now=time.monotonic()
            delay=max(.055,self.eventDeadline-now)
            if self.scanAt>now+delay:
                self.scanAt=now+delay
                if not self.wake.isActive():self.wake.start(int(delay*1000)+5)

    def listen(self,now):
        old=self.watch.child
        if old and self.watch.backend!=self.c.audio.used and self.notify:
            self.notify.setEnabled(False)
            self.notify.deleteLater()
            self.notify=None
        self.watch.start(self.c.audio.used,now)
        if self.watch.child and not self.notify:
            self.notify=QSocketNotifier(self.watch.child.stdout.fileno(),QSocketNotifier.Read,self)
            self.notify.activated.connect(self.onAudioEvent)

    def finishedJob(self):
        if not self.closing and self.clock.isActive():self.safe(self.process)

    def requestScan(self):
        self.scanAt=0
        self.wake.start(0)

    def process(self):
        now=time.monotonic()
        if self.future:
            if not self.future.done():return
            future=self.future
            self.future=None
            sent=self.sending
            self.sending=None
            try:
                result=future.result()
                self.c.accept(result)
                self.listen(now)
                self.error=''
                if self.scanAt==float("inf"):
                    self.scanAt=now+self.watch.interval(not self.isVisible())
                if sent and self.osdPending and sent==self.c.conf['target']:
                    self.signalVolume()
            except (Failure,OSError) as exc:
                self.error=i18n.readable(exc)
                self.scanAt=now+(.25 if sent else 2)
                if not sent:self.c.accept([])
            if sent:self.osdPending=False
            self.refreshHome()
            if self.page=='mixer':self.syncMixer()
        if self.pending:
            key,cmd,v=self.pending.popleft()
            def change():
                # Resolve IDs again before writing, as the server can recycle stream IDs.
                core=Core(self.c.audio)
                items=core.audio.scan()
                core.accept(items)
                if key==core.conf['target']:
                    core.adjust(cmd,v,expected=key)
                return items
            self.sending=key
            self.scanAt=float("inf")
            self.future=self.pool.submit(change)
        elif now>=self.scanAt:
            self.scanAt=float("inf")
            self.eventDeadline=now+.16
            self.future=self.pool.submit(self.c.audio.scan)
        else:
            if 0<self.scanAt-now<.22 and not self.wake.isActive():self.wake.start(int((self.scanAt-now)*1000)+5)
            return
        self.future.add_done_callback(lambda _:self.finished.emit())

    def tick(self):
        if self.closing:return
        before=self.c.conf
        self.ctrl.tick()
        self.syncLanguage()
        if self.ctrl.driver and not self.keyNotify:
            fd=getattr(self.ctrl.driver,'fd',None)
            if fd is not None:
                self.keyNotify=QSocketNotifier(fd,QSocketNotifier.Read,self)
                self.keyNotify.activated.connect(self.tick)
        self.safe(self.process)
        if before is not self.c.conf:
            self.refreshHome()
            if self.page=='mixer':self.syncMixer()
        if time.monotonic()>self.statusUntil:
            text=self.error or self.skin.warning or self.ctrl.warning or self.ctrl.focus_warning or self.watch.error
            if self.banner.text()!=text:
                self.banner.setText(text)
                self.banner.setVisible(bool(text))
        if (RUNTIME/'show').exists():
            (RUNTIME/'show').unlink(missing_ok=True)
            self.openMain()

    def refreshHome(self):
        if self.page!='home':
            if self.tray:
                conf=self.c.conf;now=self.c.current()
                self.tray.setToolTip(conf['name']+' · '+display_name(conf['apps'].get(conf['target'],{}),'—')+' · '+(tr('pause') if conf['paused'] else str(now.volume)+'%' if now else '—'))
            return
        cfg=self.c.conf;k=cfg['target'];s=self.c.current()
        state=(k,cfg['paused'],cfg['step'],cfg['name'],cfg['apps'].get(k),
               (s.volume,s.muted,s.playing) if s else None)
        if self.homeState==state and not self.pending and not self.sending and not self.vol.isSliderDown():
            return
        self.homeState=None if self.pending or self.sending or self.vol.isSliderDown() else state
        changedTarget=(k!=self.lastApp)
        if changedTarget:
            self.appImage.setPixmap(self.icon(k).pixmap(48,48));self.lastApp=k
        n=display_name(cfg['apps'].get(k,{}),tr('choose_app'))
        self.appName.setText(n);self.appName.setToolTip(n)
        self.state.setText(tr('pause') if cfg['paused'] else tr('waiting_audio') if not s else tr('muted') if s.muted else tr('playing') if s.playing else tr('idle'))
        self.pauseBtn.setIcon(self.ico('play' if cfg['paused'] else 'pause'))
        self.muteBtn.setIcon(self.ico('mute' if s and s.muted else 'volume'))
        self.vol.setEnabled(bool(s));self.muteBtn.setEnabled(bool(s));self.vol.setSingleStep(cfg['step'])
        if not self.pending and not self.sending and not self.vol.isSliderDown():
            if s and changedTarget:
                self.vol.anim.stop()
                with QSignalBlocker(self.vol):self.vol.setValue(min(100,s.volume))
            elif s:self.vol.reflect(min(100,s.volume))
            else:self.vol.setValue(0)
            self.level.setText(str(s.volume)+'%' if s else '—')
        if self.tray:self.tray.setToolTip(cfg['name']+' · '+n+' · '+self.level.text()+(' · '+tr('pause') if cfg['paused'] else ''))
        if self.volLabel:
            self.volLabel.setText(tr('paused') if cfg['paused'] else tr('enabled') if k else tr('getting_started'))
            self.volHint.setText(tr('dial_disabled') if cfg['paused'] else tr('step')+'   '+str(cfg['step'])+'%' if k else tr('select_mixer'))
    def signalVolume(self):
        if self.c.conf['osd'] and not self.isVisible():self.showPopup()
        self.refreshHome()
    def showPopup(self):
        p=self.pop;k=self.c.conf['target'];s=self.c.current()
        if not p.layout():
            v=QVBoxLayout(p);v.setContentsMargins(14,4,14,6);v.setSpacing(1)
            p.logo=QLabel();p.title=label('','small');p.pic=QLabel();p.name=label();p.level=QLabel()
            p.track=QProgressBar();p.track.setTextVisible(False);p.track.setFixedHeight(6)
            add(v,row(p.logo,(p.title,1)),row(p.pic,(p.name,1),p.level),p.track)
        p.logo.setPixmap(self.windowIcon().pixmap(13,13));p.title.setText(self.windowTitle())
        p.pic.setPixmap(self.icon(k).pixmap(16,16));p.name.setText(display_name(self.c.conf['apps'].get(k,{}),tr('application')))
        p.level.setText(str(s.volume)+'%' if s else '—');p.track.setValue(min(100,s.volume) if s else 0)
        a=(QApplication.screenAt(QCursor.pos()) or self.screen()).availableGeometry()
        p.move(a.center().x()-p.width()//2,a.bottom()-p.height()-35);p.show();self.popTimer.start(1450)
    def go(self,page):
        if self.page=='look' and page!='look':
            self.resizeFrom(self.c.conf['size'])
            self.setWindowTitle(self.c.conf['name'])
            self.pop.hide()
            self.restoreLook=None
        if self.page in ('look','picture'):
            self.previewImage=None
            self.draft=None
        if self.page=='mixer':
            if self.drag:self.dragEnd(cancel=True)
            self.rowWidgets.clear();self.panels=[];self.emptyPanel=None
        if self.body:self.base.removeWidget(self.body);self.body.hide();self.body.deleteLater()
        self.page=page;self.body=QWidget();self.base.insertWidget(0,self.body,1);self.base.addWidget(self.banner)
        v=QVBoxLayout(self.body);v.setContentsMargins(0,0,0,0);v.setSpacing(11)
        top=row();v.addLayout(top)
        title={'home':self.c.conf['name'],'settings':tr('settings'),'general':tr('general'),'look':tr('appearance'),'library':tr('app_icons'),
          'picture':tr('icon_shape'),'confirm':tr('reset_icons'),'keys':tr('hotkeys'),'mixer':tr('mixer')}[page]
        if page=='home':top.addWidget(iconLabel(self.windowIcon(),35))
        elif page!='confirm':top.addWidget(self.button('back',tr('back'),self.back))
        caption=label(title,'title' if page!='library' else '')
        if page in ('library','mixer'):caption.setWordWrap(True)
        add(top,(caption,1))
        if page=='home':
            add(top,self.button('keyboard',tr('hotkeys'),lambda:self.openKeys('home')),self.button('settings',tr('settings'),lambda:self.go('settings')))
        if page=='library':
            add(top,self.button('reset',tr('reset_all_icons'),lambda:self.go('confirm')),self.button('folder',tr('select_app'),self.choose))
        if page=='mixer':top.addWidget(self.button('refresh',tr('refresh'),self.requestScan))
        top.addWidget(self.button('close',tr('close') if page=='confirm' or not self.tray else tr('minimize_tray'),self.close))
        self.scroll=QScrollArea();self.scroll.setFrameShape(QFrame.NoFrame);self.scroll.setWidgetResizable(True)
        self.scroll.setHorizontalScrollBarPolicy(Qt.ScrollBarAlwaysOff);v.addWidget(self.scroll,1)
        contents=QWidget();self.scroll.setWidget(contents);self.layoutBox=QVBoxLayout(contents)
        self.layoutBox.setContentsMargins(1,1,1,1);self.layoutBox.setSpacing(10)
        getattr(self,page)();self.layoutBox.addStretch()
        if not self.isVisible() and self.tray and page=='settings':self.openMain()
    def back(self):
        if self.page=='home':self.close()
        else:self.go({'general':'settings','look':'settings','library':'settings','picture':'library','confirm':'library','keys':self.keyBack}.get(self.page,'home'))
    def keyPressEvent(self,e):
        if e.key()==Qt.Key_Escape:
            if self.drag:self.dragEnd(True)
            else:self.back()
        else:super().keyPressEvent(e)
    def infoPane(self,layout):
        container=QWidget();layout.setContentsMargins(0,0,0,0);layout.setSpacing(2);container.setLayout(layout)
        return container
    def home(self):
        self.lastApp=None;self.homeState=None;self.appImage=iconLabel(self.icon(''),48)
        self.appName=label('','title');self.state=label('','small');self.level=QLabel()
        self.level.setObjectName('level')
        self.muteBtn=self.button('volume',tr('toggle_mute'),lambda:self.send('toggle-mute'))
        self.vol=Volume(self.c.conf['step'])
        def changed(val):
            if self.vol.anim.state()==QAbstractAnimation.Running or not self.vol.isEnabled():return
            self.level.setText(str(val)+'%');self.send('volume',val)
        self.vol.valueChanged.connect(changed)
        self.pauseBtn=self.button('pause',tr('pause_resume'),self.pause,46)
        self.volLabel=label();self.volHint=label('','small')
        for item in (self.volLabel,self.volHint):item.setWordWrap(True)
        mixer=self.button('mixer',tr('mixer'),lambda:self.go('mixer'),52,tr('mixer'));mixer.setObjectName('row')
        self.pathEdit=QLineEdit();placeholder(self.pathEdit,tr('path_placeholder'));self.pathEdit.hide()
        self.pathEdit.returnPressed.connect(lambda:self.safe(lambda:self.choose(self.pathEdit.text())))
        def pencil():
            self.pathEdit.setVisible(not self.pathEdit.isVisible());self.pathEdit.setFocus()
        v=QVBoxLayout();add(v,self.appName,self.state)
        details=QVBoxLayout();add(details,self.volLabel,self.volHint)
        first=card(row(self.appImage,(self.infoPane(v),1),self.level),row(self.muteBtn,(self.vol,1)))
        first.setMinimumHeight(140);first.layout().setContentsMargins(21,17,20,16)
        last=card(row(self.pauseBtn,(self.infoPane(details),1),self.button('minus',tr('quieter'),lambda:self.stepVolume(-1)),self.button('plus',tr('louder'),lambda:self.stepVolume(1))))
        last.setMinimumHeight(88)
        self.layoutBox.setSpacing(14)
        add(self.layoutBox,first,
            label(tr('application'),'small'),row((mixer,1),self.button('folder',tr('choose_file'),self.choose,52),self.button('edit',tr('enter_path'),pencil,52)),
            self.pathEdit,last)
        self.refreshHome()
    def stepVolume(self,d):self.send('volume',f'{d*self.c.conf["step"]:+d}')
    def translateDialog(self):
        picker=self.fileDialog
        picker.setWindowTitle(tr('image') if picker.image else tr('select_executable'))
        if picker.image:picker.setNameFilter(tr('image_filter'))
    def pickFile(self,image=False):
        picker=QFileDialog(self)
        self.fileDialog=picker
        picker.image=image
        picker.setOption(QFileDialog.DontUseNativeDialog,True)
        picker.setFileMode(QFileDialog.ExistingFile)
        self.translateDialog()
        try:
            if picker.exec_()==QDialog.Accepted and picker.selectedFiles():return picker.selectedFiles()[0]
            return ''
        finally:
            self.fileDialog=None
            picker.deleteLater()
    def choose(self,path=None):
        if path is None:path=self.pickFile()
        if not path:return
        file=Path(path).expanduser().resolve()
        if not file.is_file() or not os.access(file,os.X_OK):raise Failure(tr('select_executable'))
        from audio import stream
        k=next((k for k,a in self.c.conf['apps'].items() if a['binary']==file.name),None)
        if not k:
            k=stream('',0,{'application.process.binary':file.name},0,False,False).key
            from core import transaction
            with transaction() as c:
                c['apps'][k]={'name':file.name[:1].upper()+file.name[1:],'binary':file.name,'icon':file.name}
                if k not in c['order']:c['order'].append(k);c['recent'].append(k)
            self.c.reload()
        if self.page=='library':self.editPicture(k)
        else:self.c.select(k);self.go('home')
    def mixer(self):
        self.rows=[]
        self.panels=[]
        self.rowWidgets={}
        self.emptyPanel=card(label(tr('no_streams'),'small',True))
        self.layoutBox.addWidget(self.emptyPanel)
        self.syncMixer()
        self.requestScan()

    def mixerRow(self,k,index,total):
        items=[]
        def pick():
            if self.page=='mixer' and k in self.c.groups:
                self.c.select(k)
                self.go('home')
        def commit(num):
            def move():
                if self.page=='mixer':self.safe(lambda:self.reorder(k,num))
            QTimer.singleShot(0,move)
        manual=self.c.conf['manual']
        pos=Position(index+1,total,commit) if manual else None
        if pos:items.append(pos)
        button=self.button('',tr('select'),pick,34,' ')
        button.setObjectName('row')
        button.setIconSize(QSize(26,26))
        button.setSizePolicy(QSizePolicy.Ignored,QSizePolicy.Fixed)
        mark=iconLabel(self.ico('check'),19)
        items.extend([(button,1),mark])
        if manual:items.append(Grip(self,k))
        panel=card(row(*items));panel.layout().setContentsMargins(8,5,6,5)
        panel.number=pos;panel.button=button;panel.mark=mark;panel.content=None
        return panel

    def syncMixer(self):
        if self.drag or isinstance(self.focusWidget(),Position):return
        cfg=self.c.conf
        rows=list(self.c.rows)
        if self.rowWidgets and bool(self.panels[0].number)!=cfg['manual']:
            for panel in self.panels:
                self.layoutBox.removeWidget(panel);panel.hide();panel.deleteLater()
            self.rowWidgets.clear()
        for key in self.rowWidgets.keys()-set(rows):
            old=self.rowWidgets.pop(key)
            self.layoutBox.removeWidget(old)
            old.hide();old.deleteLater()
        self.emptyPanel.setVisible(not rows)
        for index,k in enumerate(rows):
            panel=self.rowWidgets.get(k)
            if panel is None:
                panel=self.mixerRow(k,index,len(rows))
                self.rowWidgets[k]=panel
            item=self.layoutBox.itemAt(index)
            if not item or item.widget() is not panel:
                self.layoutBox.insertWidget(index,panel)
            app=cfg['apps'][k]
            if panel.content!=app:
                text=display_name(app)
                for attr in ('dmTip','dmText'):
                    if hasattr(panel.button,attr):delattr(panel.button,attr)
                    translated(panel.button,attr,text)
                panel.button.setText(text)
                panel.button.setAccessibleName(text)
                panel.button.setToolTip(text)
                panel.button.setIcon(self.icon(k))
                panel.content=app
            panel.mark.setVisible(k==cfg['target'])
            if panel.number:panel.number.renumber(index+1,len(rows))
        self.rows=rows
        self.panels=[self.rowWidgets[k] for k in rows]

    def reorder(self,k,num):
        if k not in self.rows:return
        self.c.move(k,num)
        if self.page!='mixer':return
        old=self.rows.index(k);offset=(old-num+1)*54
        self.syncMixer()
        def animate():
            if self.page!='mixer' or num>len(self.panels):return
            panel=self.panels[num-1];self.scroll.ensureWidgetVisible(panel,0,12)
            anim=QPropertyAnimation(panel,b'pos',panel);anim.setDuration(150)
            anim.setStartValue(panel.pos()+QPoint(0,min(50,max(-50,offset))));anim.setEndValue(panel.pos())
            anim.setEasingCurve(QEasingCurve.OutCubic);anim.start(QAbstractAnimation.DeleteWhenStopped)
        QTimer.singleShot(15,animate)
    def dragStart(self,key,point):
        self.drag=key;self.dragPoint=point;self.drop=self.rows.index(key)
        self.initial=[w.pos() for w in self.panels];self.layoutBox.setEnabled(False)
        self.panels[self.drop].setStyleSheet('QFrame#card {border:2px solid '+self.skin.get('window','--accent')+';}')
        self.panels[self.drop].raise_();self.dragTimer.start(16)
    def dragTick(self):
        if not self.drag:return
        scroll=self.scroll.verticalScrollBar();viewport=self.scroll.viewport()
        y=viewport.mapFromGlobal(self.dragPoint).y()
        if y<24 or y>viewport.height()-24:scroll.setValue(scroll.value()+(-7 if y<24 else 7))
        y+=scroll.value()
        idx=self.rows.index(self.drag);size=self.panels[idx].height()
        self.drop=min(range(len(self.rows)),key=lambda i:abs(self.initial[i].y()+size//2-y))
        for i,p in enumerate(self.panels):
            dy=-1 if idx<i<=self.drop else 1 if self.drop<=i<idx else 0
            goal=self.initial[i+dy].y()
            if i==idx:
                p.move(p.x(),max(0,min(y-size//2,self.initial[-1].y())))
            else:p.move(p.x(),round((p.y()+goal*2)/3))
    def dragEnd(self,cancel=False):
        if not self.drag:return
        self.dragTimer.stop();key=self.drag;self.drag=None;self.layoutBox.setEnabled(True)
        self.panels[self.rows.index(key)].setStyleSheet('')
        for w,p in zip(self.panels,self.initial):w.move(p)
        if not cancel:self.safe(lambda:self.reorder(key,self.drop+1))
    def settings(self):
        for ico,text,dest in [('mixer',tr('general'),'general'),('corners',tr('appearance'),'look'),('image',tr('app_icons'),'library'),('keyboard',tr('hotkeys'),'keys')]:
            b=self.button(ico,text,lambda d=dest:self.openKeys('settings') if d=='keys' else self.go(d),66,text)
            b.setObjectName('menuRow');self.layoutBox.addWidget(b)
        if not self.tray:self.layoutBox.addWidget(label(tr('tray_unavailable'),'small',True))
    def general(self):
        cfg=self.c.conf
        step=QSlider(Qt.Horizontal);step.setRange(1,10);step.setValue(cfg['step']);step.setTickPosition(QSlider.TicksBelow);step.setTickInterval(1)
        n=QLabel(str(step.value())+'%')
        step.valueChanged.connect(lambda v:(self.c.change(step=v),n.setText(str(v)+'%')))
        def autostart(on):
            if on:
                AUTO.parent.mkdir(exist_ok=True,parents=True)
                text=(HERE/'dialmix.desktop').read_text().replace('Exec=dialmix-gui','Exec="'+str(os.getenv('DIALMIX_IMAGE') or HERE/'dialmix-gui').replace('"','\\"')+'" --tray')
                atomic(AUTO,text.encode())
            else:AUTO.unlink(missing_ok=True)
        self.langChoice=selector([i18n.name(k) for k in i18n.languages],i18n.languages.index(self.localeCode),self.changeLanguage)
        self.langChoice.setObjectName('language')
        self.langChoice.setAccessibleName(tr('language'))
        self.langChoice.setSizePolicy(QSizePolicy.Fixed,QSizePolicy.Fixed)
        self.langChoice.setFixedWidth(115)
        self.layoutBox.setSpacing(7)
        mode=selector([tr('activity'),tr('manual')],int(cfg['manual']),lambda i:self.c.change(manual=bool(i)))
        mode.setMinimumWidth(138)
        add(self.layoutBox,card(row((label(tr('language')),1),self.langChoice),row((label(tr('step')),1),n),step),
            card(check(tr('show_osd'),cfg['osd'],lambda on:self.c.change(osd=on)),
                 check(tr('login'),AUTO.exists(),lambda on:self.safe(lambda:autostart(on))),
                 row((label(tr('test')),1),self.button('minus',tr('quieter'),lambda:self.stepVolume(-1)),self.button('plus',tr('louder'),lambda:self.stepVolume(1)))),
            card(row((label(tr('app_order'),'small'),1),(mode,1),self.button('reset',tr('reset_order'),lambda:self.c.change(order=list(cfg['apps']))))))
    def openKeys(self,origin):
        self.keyBack=origin;self.go('keys')
    def keys(self):
        entries=['pause']+list(self.c.conf['apps'])
        choice=AppChoice()
        choice.setMinimumWidth(0);choice.setSizePolicy(QSizePolicy.Ignored,QSizePolicy.Fixed)
        choice.dmItems=[tr('pause')]+[display_name(d) for d in self.c.conf['apps'].values()]
        for k,text in zip(entries,choice.dmItems):choice.addItem(text,k)
        combo=QKeySequenceEdit()
        keyField=combo.findChild(QLineEdit)
        placeholder(keyField,tr('press_keys'))
        combo.editingFinished.connect(lambda:keyField.setPlaceholderText(tr('press_keys')))
        def bind():
            key=choice.currentData();s=combo.keySequence().toString(QKeySequence.PortableText)
            if not s:raise Failure(tr('press_combo'))
            self.c.bind(key,s);self.go('keys')
        add(self.layoutBox,card(choice,row((combo,1),self.button('check',tr('save_hotkey'),bind))),
            label(tr('combo_hint'),'small'))
        for k,s in self.c.conf['keys'].items():
            text=tr('pause') if k=='pause' else display_name(self.c.conf['apps'][k])
            def select(key=k,shortcut=s):
                choice.setCurrentIndex(entries.index(key));combo.setKeySequence(QKeySequence(shortcut));combo.setFocus()
            b=self.button('keyboard',text,select,42,text+'    '+s);b.setObjectName('row')
            if isinstance(text,i18n.Text):b.dmFormat=lambda shortcut=s,name=text:name.resolve()+'    '+shortcut
            self.layoutBox.addLayout(row((b,1),self.button('delete',tr('remove'),lambda key=k:(self.c.bind(key,''),self.go('keys')))))
        info=label(tr('desktop_hint'),'small')
        info.setWordWrap(True);self.layoutBox.addWidget(info)
    def library(self):
        search=QLineEdit();placeholder(search,tr('search'))
        self.layoutBox.addWidget(search)
        buttons=[]
        for k,d in self.c.conf['apps'].items():
            text=display_name(d)
            b=self.button('',text,lambda key=k:self.editPicture(key),49,'  '+text);b.setObjectName('row')
            if isinstance(text,i18n.Text):b.dmFormat=lambda name=text:'  '+name.resolve()
            b.setIcon(self.icon(k));b.setIconSize(QSize(27,27));self.layoutBox.addWidget(b);buttons.append(b)
        search.textChanged.connect(lambda s:[b.setVisible(s.casefold() in b.text().casefold()) for b in buttons])
    def confirm(self):
        def reset():
            for k in self.c.conf['apps']:(ICONS/(k+'.png')).unlink(missing_ok=True)
            shapes=self.c.conf['shapes'];self.c.change(shapes={'logo':shapes.get('logo',0)})
            image_for.cache_clear();cached_icon.cache_clear();self.go('library')
        add(self.layoutBox,card(22,row(None,iconLabel(self.ico('reset'),58),None),20,
            label(tr('confirm_icons'),'title',True),label(tr('keep_logo'),'small',True),25),
            row(self.button('close',tr('cancel'),self.back,48),(self.button('',tr('apply'),reset,48,tr('apply')),1)))
    def editPicture(self,key):
        self.pictureKey=key;self.go('picture')
    def shapeControls(self,key,shape,show):
        shared=key not in ('logo','all')
        slider=QSlider(Qt.Horizontal);slider.setRange(0,50);slider.setValue(shape_radius(shape))
        if shape<100:slider.hide()
        def update(idx):
            slider.setVisible(idx==2)
            value=[0,1,100+slider.value(),-1][idx]
            if key=='all':self.appShape=value
            else:self.shapeDraft=value
            show()
        if key=='all':self.appShape=shape
        else:self.shapeDraft=shape
        combo=selector([tr('square'),tr('rounded'),tr('custom_radius')]+([tr('inherited')] if shared else []),3 if shape<0 else 2 if shape>=100 else shape,update)
        slider.valueChanged.connect(lambda n:update(2))
        return row((combo,1),(slider,1))
    def prepareIcon(self,k,view,n):
        self.draft=None;self.resetImage=False
        d=self.c.conf['apps'].get(k,{})
        def preview():
            shape=self.shapeDraft if self.shapeDraft!=-1 else self.c.conf['shapes'].get('all',0)
            icon,binary=d.get('icon',''),d.get('binary','')
            if self.draft is None and not self.resetImage:
                value=cached_icon(k,icon,binary,shape,256 if n*self.devicePixelRatioF()>128 else 128)
            else:
                img=self.draft or image_for(k,icon,binary,True)
                value=render_icon(img,shape,256)
            view.setPixmap(value.pixmap(n,n))
        def load():
            file=self.pickFile(True)
            if file:
                img=read_image(file)
                if img.isNull():raise Failure(tr('bad_image'))
                self.draft=img;self.resetImage=False;preview()
        def reset():
            self.draft=None;self.resetImage=True
            group.itemAt(0).widget().setCurrentIndex(0 if k in ('logo','all') else 3);preview()
        self.previewImage=preview
        group=self.shapeControls(k,self.c.conf['shapes'].get(k,0 if k in ('logo','all') else -1),preview);preview()
        return group,load,reset
    def persistIcon(self,key,**changes):
        path=ICONS/(key+'.png')
        if self.resetImage:path.unlink(missing_ok=True)
        if self.draft is not None:writeImage(path,self.draft)
        shapes=dict(self.c.conf['shapes'])
        if self.shapeDraft<0:shapes.pop(key,None)
        else:shapes[key]=self.shapeDraft
        if key=='logo':shapes['all']=self.appShape
        self.c.change(shapes=shapes,**changes)
        if self.resetImage or self.draft is not None:
            image_for.cache_clear();cached_icon.cache_clear()
    def picture(self):
        k=self.pictureKey;view=QLabel();view.setFixedSize(106,106)
        group,load,reset=self.prepareIcon(k,view,106)
        change=row(None,self.button('upload',tr('upload'),load),self.button('reset',tr('original'),reset),None)
        add(self.layoutBox,card(row(None,view,None),label(display_name(self.c.conf['apps'][k]),'',True),change,group),
            self.button('',tr('apply'),lambda:(self.persistIcon(k),self.go('library')),48,tr('apply')))
    def look(self):
        def toggle():
            self.c.change(dark=not self.c.conf['dark']);reloadCSS()
        def reloadCSS():
            current=name.text();shape=self.shapeDraft;draft=self.draft;clear=self.resetImage
            sizes=dict(self.sizes);tab=tabs.currentIndex();appShape=self.appShape;section=windowTab.isChecked()
            self.applySkin();self.go('look')
            self.restoreLook(current,shape,draft,clear,sizes,tab,appShape,section)
        def builtin(active):
            self.c.change(**{stockKey:active});reloadCSS()
        def editCSS():
            if not QDesktopServices.openUrl(QUrl.fromLocalFile(str(self.skin.file))):self.tell(str(self.skin.file))
        dark=self.c.conf['dark'];view=QLabel();view.setFixedSize(50,50)
        group,load,reset=self.prepareIcon('logo',view,50)
        name=QLineEdit(self.c.conf['name']);name.setMaxLength(48)
        name.textChanged.connect(lambda t:self.setWindowTitle(t.strip() or 'DialMix'))
        stockKey='stockDark' if dark else 'stockLight'
        def titleText():return (tr('dark') if dark else tr('light'))+' · '+(tr('default_style') if self.c.conf[stockKey] else self.skin.file.name)
        themeTitle=label(titleText())
        themeTitle.dmFormat=titleText
        theme=card(row((themeTitle,1),
          self.button('sun' if dark else 'moon',tr('toggle_theme'),toggle,32),self.button('edit',tr('edit_css'),editCSS,32),self.button('reload',tr('reload_css'),lambda:builtin(False),32),self.button('reset',tr('stock_theme'),lambda:builtin(True),32)))
        apps=self.shapeControls('all',self.c.conf['shapes'].get('all',0),lambda:None)
        logo=card(row(view,(name,1),self.button('reset',tr('reset_name'),lambda:name.setText('DialMix'),30),
                 self.button('upload',tr('upload_logo'),load,30),self.button('reset',tr('reset_logo'),reset,30)),label(tr('logo_shape'),'small'),group,label(tr('apps_shape'),'small'),apps)
        self.sizes=dict(self.c.conf['size']);self.loading=False
        fields=[QSpinBox() for _ in range(3)]
        slider=QSlider(Qt.Horizontal)
        def changed(i,v):
            if self.loading:return
            key=('window','popup')[tabs.currentIndex()]+('width','height','border-radius')[i]
            self.sizes[key]=v;self.resizeFrom(self.sizes)
            if i==2:slider.setValue(v)
            if tabs.currentIndex():self.showPopup()
        def switch(i):
            self.loading=True
            dims=self.dimensions(self.sizes)[3*i:3*i+3]
            ranges=((170,700),(48,210),(0,70)) if i else ((352,950),(348,920),(0,50))
            for j,field in enumerate(fields):field.setRange(*ranges[j]);field.setValue(dims[j])
            slider.setRange(*ranges[2]);slider.setValue(dims[2])
            self.loading=False
            if i:self.showPopup()
        tabs=selector([tr('main_window'),tr('tray_window')],0,switch)
        for i,f in enumerate(fields):f.valueChanged.connect(lambda n,j=i:changed(j,n))
        slider.valueChanged.connect(fields[2].setValue);switch(0)
        def preset(i):
            if i:fields[2].setValue(((0,10,26,44),(0,8,16,30))[tabs.currentIndex()][i-1])
        styles=selector([tr('radius'),tr('square'),tr('slight'),tr('round'),tr('strong')],0,preset)
        styles.setSizePolicy(QSizePolicy.Fixed,QSizePolicy.Fixed)
        styles.setFixedWidth(110)
        windows=card(row((tabs,1),fields[0],QLabel('×'),fields[1]),row(styles,(slider,1),fields[2]))
        def save():
            self.persistIcon('logo',name=name.text().strip() or 'DialMix',size=self.sizes)
            self.applySkin()
            self.go('settings')
        def restore():
            self.sizes={};name.setText('DialMix');reset();apps.itemAt(0).widget().setCurrentIndex(0);switch(tabs.currentIndex());self.resizeFrom({})
        def reapply(current,shape,draft,clear,sizes,tab,appShape,section):
            apps.itemAt(0).widget().setCurrentIndex(2 if appShape>=100 else appShape)
            if appShape>=100:apps.itemAt(1).widget().setValue(shape_radius(appShape))
            chooseSection(section)
            name.setText(current);self.draft=draft;self.resetImage=clear;self.sizes=sizes
            group.itemAt(0).widget().setCurrentIndex(2 if shape>=100 else shape)
            if shape>=100:group.itemAt(1).widget().setValue(shape_radius(shape))
            self.shapeDraft=shape;self.previewImage();self.resizeFrom(sizes)
            tabs.setCurrentIndex(tab);switch(tab)
        self.restoreLook=reapply
        def chooseSection(second):
            themeTab.setChecked(not second);windowTab.setChecked(second)
            theme.setVisible(not second);logo.setVisible(not second);windows.setVisible(second)
            if not second:self.pop.hide()
        themeTab=self.button('',tr('theme_icon'),lambda:chooseSection(False),34,tr('theme_icon'))
        windowTab=self.button('',tr('windows'),lambda:chooseSection(True),34,tr('windows'))
        for b in (themeTab,windowTab):
            b.setObjectName('tab');b.setCheckable(True)
        self.layoutBox.setSpacing(7)
        add(self.layoutBox,row((themeTab,1),(windowTab,1)),theme,logo,windows,row(self.button('reset',tr('reset_look'),restore,43),(self.button('',tr('apply'),save,43,tr('apply')),1)))
        chooseSection(False)

def main():
    QApplication.setAttribute(Qt.AA_EnableHighDpiScaling);QApplication.setAttribute(Qt.AA_UseHighDpiPixmaps)
    app=QApplication(sys.argv);app.setApplicationName('DialMix');app.setDesktopFileName('dialmix')
    lock=QLockFile(str(RUNTIME/'gui.lock'))
    if not lock.tryLock(0):(RUNTIME/'show').touch();return 0
    core,path=load_profile()
    message=tr('config_saved')+' '+path if path else ''
    win=App(core);app.setQuitOnLastWindowClosed(False)
    if message:win.tell(message)
    if '--tray' not in sys.argv or not win.tray:win.show()
    signal.signal(signal.SIGINT,lambda *_:app.quit())
    return app.exec_()
if __name__=='__main__':sys.exit(main())
