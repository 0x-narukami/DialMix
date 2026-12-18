import i18n
from i18n import tr
from PyQt5.QtCore import *
from PyQt5.QtWidgets import *
from PyQt5.QtGui import *
from PyQt5.QtSvg import QSvgRenderer
from core import HERE,CONFIG,ICONS,shape_radius,atomic
from functools import lru_cache
import re

def rounded(rect,r):
    r=min(max(0,r),rect.width()/2,rect.height()/2)
    a,b,c,d=rect.left(),rect.top(),rect.right(),rect.bottom()
    p=QPainterPath();p.moveTo(a+r,b);p.lineTo(c-r,b)
    u=.29*r
    p.cubicTo(c-u,b,c,b+u,c,b+r);p.lineTo(c,d-r)
    p.cubicTo(c,d-u,c-u,d,c-r,d);p.lineTo(a+r,d)
    p.cubicTo(a+u,d,a,d-u,a,d-r);p.lineTo(a,b+r)
    p.cubicTo(a,b+u,a+u,b,a+r,b);p.closeSubpath();return p

class Skin:
    def __init__(self,dark,stock=False):
        self.file=CONFIG/('dark.css' if dark else 'style.css')
        default=(HERE/self.file.name).read_text(encoding='utf8')
        self.warning=""
        self.rules={};self.parse(default)
        if stock:return
        try:
            if not self.file.exists():
                atomic(self.file,default.encode())
                return
            with self.file.open('rb') as f:raw=f.read(65537)
            if len(raw)>65536:raise ValueError(tr('css_limit'))
            text=raw.decode('utf-8-sig')
            if text!=default:self.parse(text)
        except (OSError,ValueError) as exc:
            self.warning=tr('css_fallback')+f' · {self.file.name}'
    def parse(self,text):
        clean=re.sub(r'/\*.*?\*/','',text,flags=re.S)
        blocks=re.findall(r'([.\w:-]+)\s*\{([^{}]*)\}',clean)
        if not blocks or len(blocks)!=clean.count('{') or len(blocks)!=clean.count('}'):
            raise ValueError(tr('css_syntax'))
        for selector,body in blocks:
            for k,v in re.findall(r'([\w-]+)\s*:\s*([^;]+)',body):
                v=v.strip()
                if v.startswith('var('):v=self.rules.get((':root',v[4:-1].strip()),'')
                color=re.fullmatch(r'#[\da-fA-F]{3}(?:[\da-fA-F]{3})?',v)
                number=re.fullmatch(r'(?:\d{1,5}(?:\.\d{1,6})?|\.\d{1,6})(?:px|%)?',v)
                numeric=k in ('height','width','opacity','border-radius','--icon-size','--stroke','--thumb-size')
                if (selector==':root' and (number or color)) or (number if numeric else color):
                    self.rules[selector,k]=v
                else:self.warning=tr('css_invalid')+f' {selector} {k}'
    def get(self,sel,key='background-color',default='#2477da'):return self.rules.get(('.'+sel,key),default)
    def dim(self,sel,key,d=0):
        try:return int(self.get(sel,key,str(d)).removesuffix('px'))
        except ValueError:return d
    def opacity(self,sel):
        v=self.get(sel,'opacity','1')
        try:return max(.1 if sel=='popup' else .4,min(1,float(v[:-1])/100 if v.endswith('%') else float(v)))
        except ValueError:return 1.
    def qss(self):
        g=self.get
        return f'''
        QWidget {{color:{g('window','color')};background:transparent;font-size:14px;}}
        QFrame#card {{background:{g('card')};border-radius:{g('card','border-radius')};}}
        QLabel#title {{font-size:21px;font-weight:600;}}
        QLabel#level {{font-size:28px;font-weight:600;}}
        QLabel#small {{font-size:12px;color:{g('window','--secondary')};}}
        QPushButton,QLineEdit,QComboBox,QSpinBox,QKeySequenceEdit {{background:{g('button')};border:0;border-radius:{g('button','border-radius')};padding:6px;}}
        QLineEdit,QComboBox,QSpinBox,QKeySequenceEdit {{background:{g('window')};border-radius:8px;min-height:20px;}}
        QLineEdit:focus,QSpinBox:focus {{border:1px solid {g('window','--accent')};}}
        QPushButton:hover {{background:{g('button:hover')};}}
        QPushButton:pressed {{background:{g('button:active')};}}
        QPushButton#menuRow {{text-align:left;padding-left:18px;font-size:16px;font-weight:600;}}
        QPushButton#row {{text-align:left;padding-left:9px;font-weight:600;}}
        QPushButton#primary,QPushButton:checked {{background:{g('primary')};color:{g('primary','color')};font-weight:bold;}}
        QPushButton#primary:hover {{background:{g('primary:hover')};}}
        QComboBox QAbstractItemView,QMenu,QToolTip {{background:{g('card')};color:{g('window','color')};selection-background-color:{g('button:hover')};}}
        QMenu::item {{padding:7px 15px;}} QMenu::item:selected {{background:{g('button:hover')};}}
        QScrollBar:vertical {{width:6px;}} QScrollBar::handle:vertical {{background:{g('slider')};border-radius:3px;min-height:18px;}}
        QScrollBar::add-line:vertical,QScrollBar::sub-line:vertical {{height:0;}}
        QProgressBar {{border:0;background:{g('popup','--track')};border-radius:3px;}}
        QProgressBar::chunk {{background:{g('popup','--end')};border-radius:3px;}}
        QCheckBox::indicator {{width:26px;height:16px;border-radius:8px;background:{g('slider')};}}
        QCheckBox::indicator:checked {{background:{g('window','--accent')};}}
        QSlider::groove:horizontal {{height:{g('slider','height')};border-radius:4px;background:{g('slider')};}}
        QSlider::sub-page:horizontal {{background:qlineargradient(x1:0,y1:0,x2:1,y2:0,stop:0 {g('slider','--start')},stop:1 {g('slider','--end')});border-radius:4px;}}
        QSlider::handle:horizontal {{background:{g('slider','--thumb-color')};border:3px solid {g('slider','--end')};width:14px;margin:-6px 0;border-radius:10px;}}
        '''

@lru_cache(maxsize=144)
def glyph(name,tint,stroke=2):
    data=(HERE/'icons'/(name+'.svg')).read_bytes().replace(b'currentColor',tint.encode()).replace(b'stroke-width="2"',f'stroke-width="{stroke}"'.encode())
    svg=QSvgRenderer(data);pm=QPixmap(96,96);pm.fill(Qt.transparent)
    paint=QPainter(pm);paint.setRenderHint(QPainter.Antialiasing);svg.render(paint);paint.end()
    return QIcon(pm)

def read_image(path):
    reader=QImageReader(str(path));reader.setAutoTransform(True)
    sz=reader.size()
    if not sz.isValid() or sz.width()*sz.height()>67108864:return QImage()
    if reader.format()==b'svg' or max(sz.width(),sz.height())>768:
        reader.setScaledSize(sz.scaled(512,512,Qt.KeepAspectRatio))
    return reader.read()

def render_icon(img,mode,n):
    if img.isNull():return QIcon()
    result=QPixmap(n,n);result.fill(Qt.transparent)
    paint=QPainter(result);paint.setRenderHints(QPainter.Antialiasing|QPainter.SmoothPixmapTransform)
    sz=img.size().scaled(n,n,Qt.KeepAspectRatio)
    box=QRectF((n-sz.width())/2,(n-sz.height())/2,sz.width(),sz.height())
    paint.setClipPath(rounded(box,shape_radius(mode)*min(box.width(),box.height())/100))
    paint.drawImage(box,img);paint.end();return QIcon(result)

@lru_cache(maxsize=32)
def image_for(key,icon,binary,original=False):
    if not original:
        file=ICONS/(key+'.png')
        if file.is_file():
            img=read_image(file)
            if not img.isNull():return img
    if key=='logo':return read_image(HERE/'dialmix.png')
    for candidate in (icon,binary):
        if candidate and '/' not in candidate:
            obj=QIcon.fromTheme(candidate)
            if not obj.isNull():return obj.pixmap(256,256).toImage()
    return glyph('app-placeholder','#418ce9').pixmap(128,128).toImage()

@lru_cache(maxsize=48)
def cached_icon(key,icon,binary,mode,size=128):
    return render_icon(image_for(key,icon,binary),mode,size)

class Volume(QSlider):
    def __init__(self,step):
        super().__init__(Qt.Horizontal);self.setRange(0,100);self.setSingleStep(step);self.setMinimumHeight(30)
        self.anim=QPropertyAnimation(self,b'value',self);self.anim.setDuration(125);self.anim.setEasingCurve(QEasingCurve.OutCubic)
    def keyPressEvent(self,e):self.anim.stop();super().keyPressEvent(e)
    def posValue(self,e):return max(0,min(100,round((e.x()-10)*100/max(1,self.width()-20))))
    def mousePressEvent(self,e):
        if e.button()==Qt.LeftButton:self.anim.stop();self.setSliderDown(True);self.setValue(self.posValue(e))
    def mouseMoveEvent(self,e):
        if self.isSliderDown():self.setValue(self.posValue(e))
    def mouseReleaseEvent(self,e):self.setSliderDown(False)
    def wheelEvent(self,e):
        self.anim.stop();self.setValue(self.value()+self.singleStep()*(1 if e.angleDelta().y()>0 else -1));e.accept()
    def reflect(self,n):
        if self.isSliderDown() or n==self.value():return
        self.anim.stop();self.anim.setStartValue(self.value());self.anim.setEndValue(n);self.anim.start()

class Surface(QWidget):
    def __init__(self,pop=False):
        super().__init__(None,Qt.FramelessWindowHint|(Qt.Tool|Qt.WindowStaysOnTopHint|Qt.WindowDoesNotAcceptFocus if pop else Qt.Window))
        self.setAttribute(Qt.WA_TranslucentBackground)
        if pop:self.setAttribute(Qt.WA_ShowWithoutActivating);self.setAttribute(Qt.WA_TransparentForMouseEvents)
        self.r=26;self.bg='#f0f4fa'
    def paintEvent(self,e):
        paint=QPainter(self);paint.setRenderHint(QPainter.Antialiasing)
        paint.fillPath(rounded(QRectF(self.rect()),self.r),QColor(self.bg))
    def mousePressEvent(self,e):
        if e.button()==Qt.LeftButton and self.windowHandle():self.windowHandle().startSystemMove()

class Position(QLineEdit):
    def __init__(self,index,n,commit):
        super().__init__(str(index));self.old=index;self.commit=commit
        self.setAlignment(Qt.AlignCenter);self.setFixedSize(38,26);self.setMaxLength(len(str(n))+1)
        self.setValidator(QIntValidator(1,n,self));self.setStyleSheet('font-size:12px;padding:1px;min-height:16px;border-radius:5px')
        self.dmTip=tr('edit_position');self.setToolTip(self.dmTip)
    def renumber(self,index,total):
        if self.validator().top()!=total:
            self.validator().setTop(total)
            self.setMaxLength(len(str(total))+1)
        if self.old!=index:
            self.old=index
            self.setText(str(index))
    def mousePressEvent(self,e):
        first=not self.hasFocus();super().mousePressEvent(e)
        if first:self.selectAll()
    def focusInEvent(self,e):super().focusInEvent(e);QTimer.singleShot(0,self.selectAll)
    def focusOutEvent(self,e):
        super().focusOutEvent(e);v=self.text()
        self.setText(str(self.old))
        if v.isdecimal() and not v.startswith('0') and int(v)!=self.old and self.validator().validate(v,0)[0]==QValidator.Acceptable:
            self.commit(int(v))
    def keyPressEvent(self,e):
        if e.key()==Qt.Key_Escape:self.setText(str(self.old));self.clearFocus()
        elif e.key() in (Qt.Key_Return,Qt.Key_Enter):self.clearFocus()
        else:super().keyPressEvent(e)

class Grip(QLabel):
    def __init__(self,win,key):
        super().__init__();self.win=win;self.key=key;self.setFixedWidth(34)
        self.setPixmap(win.ico('grip-vertical').pixmap(22,22));self.setCursor(Qt.OpenHandCursor)
        self.dmTip=tr('drag');self.setToolTip(self.dmTip)
    def mousePressEvent(self,e):
        if e.button()==Qt.LeftButton:self.win.dragStart(self.key,e.globalPos())
    def mouseMoveEvent(self,e):
        if self.win.drag:self.win.dragPoint=e.globalPos()
    def mouseReleaseEvent(self,e):self.win.dragEnd()
