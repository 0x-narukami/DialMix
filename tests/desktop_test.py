"""X11 and Wayland selection, command parsing and DBus payloads with simulated sessions."""
import os
os.environ.pop('LC_ALL',None)
os.environ['LC_MESSAGES']='ru_RU.UTF-8'
import os,sys,tempfile
from pathlib import Path
from unittest.mock import patch,Mock
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'linux'))
tmp=tempfile.TemporaryDirectory()
for k in ('XDG_RUNTIME_DIR','XDG_CONFIG_HOME','XDG_DATA_HOME'):os.environ[k]=tmp.name
import desktop as d
from core import Core
with patch.dict(os.environ,{'DISPLAY':':77'},clear=True),patch.object(d,'WAYLAND',False),patch.object(d.shutil,'which',return_value='/usr/bin/xprop'),patch.object(d,'run',side_effect=['window id # 0x11a','_NET_WM_PID(CARDINAL) = 1234']):
    assert d.focus_pid()==1234
with patch.dict(os.environ,{'WAYLAND_DISPLAY':'wayland-0'},clear=True),patch.object(d,'WAYLAND',True):
    with patch.object(d.shutil,'which',return_value=None):assert d.focus_pid()==-1
    with patch.dict(os.environ,{'SWAYSOCK':'sway'}),patch.object(d,'run',return_value='{"nodes":[{"floating_nodes":[{"focused":true,"pid":123}]}]}'):
        assert d.focus_pid()==123
    with patch.dict(os.environ,{'HYPRLAND_INSTANCE_SIGNATURE':'hypr'}),patch.object(d,'run',return_value='{"pid":456}'):
        assert d.focus_pid()==456
    c=Core();ctrl=d.Controls(c)
    with patch.object(d,'focus_pid',return_value=-1):ctrl.tick()
    assert 'Wayland' in ctrl.warning and not ctrl.driver
    ctrl.close()
    with patch.object(d,'Portal',side_effect=RuntimeError('test')):
        ctrl=d.Controls(c,True);ctrl.tick()
        assert 'dialmix up' in ctrl.warning
        ctrl.close()
with patch.dict(os.environ,{'DISPLAY':':77'},clear=True),patch.object(d,'WAYLAND',False),patch.object(d,'focus_pid',return_value=0):
    c=Core();c.bind('pause','Ctrl+P');c.change(target='Test')
    with patch.object(d,'XKeys') as k:
        first=d.Controls(c);second=d.Controls(c,True)
        first.tick();second.tick()
        assert k.call_count==1 and k.return_value.bind.call_args.args[0]['up']=='XF86AudioRaiseVolume'
        assert second.driver is None
        first.fire('pause');first.next=0;first.tick()
        assert k.return_value.bind.call_args.args[0]=={'pause':'Ctrl+P'}
        first.close();second.next=0;second.tick()
        assert k.call_count==2
        second.close()
try:from gi.repository import GLib
except ImportError:print('GI unavailable. Skipped portal payload');sys.exit()
portal=d.Portal.__new__(d.Portal)
portal.tokens=[];portal.conn=Mock();portal.V=GLib.Variant;portal.session=None;portal.report=Mock()
requests=[]
def request(name,params,token,cb):
    requests.append((name,params.unpack()))
    if name=='CreateSession':cb(0,{'session_handle':'/test/session'})
    if name=='BindShortcuts':cb(0,{'shortcuts':[1,2,3]})
portal.request=request
portal.bind({'pause':'Ctrl+P',**d.MEDIA})
assert requests[-1][0]=='BindShortcuts' and requests[-1][1][1][0][1]['preferred_trigger']=='CTRL+p'
assert not portal.report.called
portal.fire=Mock();portal.activated('/other','up');assert not portal.fire.called
portal.activated('/test/session','pause');portal.fire.assert_called_once_with('pause');portal.close()
print('Desktop adapters, shortcut ownership, fallback and GLib signatures OK')
