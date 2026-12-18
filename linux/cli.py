#!/usr/bin/env python3
import os,sys
if __name__=='__main__' and sys.argv[1:] in (['version'],['--version']):
    print('DialMix 4.2 Linux x86-64')
    sys.exit(0)
import i18n
from i18n import tr
from types import SimpleNamespace
import curses, json, time, subprocess, fcntl
from audio import AudioWatch
from core import load_profile,Failure,lib,RUNTIME,display_name

def execute(c,a):
    cmd=a.command
    if cmd in ('list','refresh','select','volume','mute','unmute','toggle-mute','move','status','up','down'):c.scan()
    if cmd in ('list','refresh'):
        return [dict(index=i+1,id='@'+k,name=c.conf['apps'][k]['name'],volume=c.groups[k][0].volume,
                     muted=c.groups[k][0].muted,streams=len(c.groups[k])) for i,k in enumerate(c.rows)]
    if cmd=='select':c.select(c.resolve(a.app))
    elif cmd in ('volume','mute','unmute','toggle-mute'):c.adjust(cmd,getattr(a,'level',None))
    elif cmd in ('up','down'):
        if c.conf['paused']:raise Failure(tr('paused_error'),5)
        c.adjust('volume',('+' if cmd=='up' else '-')+str(c.conf['step']))
    elif cmd=='pause':c.pause()
    elif cmd=='order':
        if a.mode=='reset':c.change(order=list(c.conf['apps']))
        elif a.mode in ('auto','manual'):c.change(manual=a.mode=='manual')
        else:raise Failure(tr('invalid_order'),2)
    elif cmd=='move':
        if not a.position.isdecimal() or len(a.position)>6:raise Failure(tr('invalid_number'),2)
        c.move(c.resolve(a.app),int(a.position))
    elif cmd=='step':
        if a.value not in map(str,range(1,11)):raise Failure(tr('step_range'),2)
        c.change(step=int(a.value))
    elif cmd in ('bind','unbind','keys'):
        if cmd!='keys':
            k='pause' if a.app=='pause' else c.resolve(a.app,True)
            c.bind(k,getattr(a,'shortcut',''))
        return c.conf['keys']
    elif cmd=='reset':c.reset()
    s=c.current();key=c.conf['target']
    return dict(app=c.conf['apps'].get(key,{}).get('name'),id='@'+key if key else None,
                volume=s.volume if s else None,muted=s.muted if s else None,
                paused=c.conf['paused'],step=c.conf['step'],order='manual' if c.conf['manual'] else 'auto')

def human(data,c):
    if isinstance(data,list):
        print(tr('app_count',count=len(data)))
        for item in data:
            sound=tr('muted') if item['muted'] else tr('sound')
            print(f"{item['index']:>3}  {item['id']}  {display_name(c.conf['apps'][item['id'][1:]])}  ·  {item['volume']}%  ·  {sound}")
    elif 'app' in data:
        level=str(data['volume'])+'%' if data['volume'] is not None else '—'
        sound=tr('muted') if data['muted'] else tr('sound') if data['muted'] is not None else '—'
        print(tr('application'),display_name(c.conf['apps'].get(c.conf['target'],{}),'—'),data['id'] or '')
        print(tr('volume'),level,'·',sound,'·',tr('paused') if data['paused'] else tr('enabled'))
        print(tr('step'),str(data['step'])+'%','·',tr('app_order'),tr('manual') if data['order']=='manual' else tr('automatic'))
    else:
        if not data:print(tr('hotkey_empty'))
        for key,v in data.items():print(tr('pause') if key=='pause' else key,v)

def output(data,machine,pretty=False,core=None):
    if machine:print(json.dumps(data,ensure_ascii=False))
    elif pretty:human(data,core)
    elif isinstance(data,list):
        for row in data:print('\t'.join(map(str,row.values())))
    else:print('  '.join(f'{k}={v}' for k,v in data.items()))

def tui(stdscr,c):
    from desktop import Controls
    try:curses.curs_set(0)
    except curses.error:pass
    stdscr.keypad(True);stdscr.timeout(120)
    curses.mousemask(curses.ALL_MOUSE_EVENTS)
    accent=curses.A_BOLD
    if curses.has_colors():
        curses.start_color()
        try:curses.use_default_colors();curses.init_pair(1,curses.COLOR_CYAN,-1);accent|=curses.color_pair(1)
        except curses.error:pass
    previous=None
    editNames={}
    audio_error=''
    monitor=AudioWatch();ctrl=Controls(c);next_scan=0;idx=first=0;mode='';message='';editing=None;edit=''
    def adjust(command,value=None):
        target=c.conf['target']
        c.scan()
        c.adjust(command,value,expected=target)
    def write(y,x,text,attr=0):
        if 0<=y<h and x<w-1:
            try:stdscr.addnstr(y,x,text,w-x-1,attr)
            except curses.error:pass
    try:
        while True:
            ctrl.tick()
            if i18n.activate(c.conf['language']) or not editNames:
                editNames={'number':tr('number'),'pause':tr('pause'),'shortcut':tr('shortcut'),'tui_confirm':tr('tui_confirm')}
                message=audio_error=ctrl.warning=ctrl.focus_warning=''
                previous=None
            if monitor.changed():next_scan=0
            if time.monotonic()>=next_scan and not editing:
                chosen=c.rows[idx] if idx<len(c.rows) else None
                try:
                    c.scan()
                    monitor.start(c.audio.used,time.monotonic())
                    audio_error=''
                except Failure as e:
                    c.accept([])
                    audio_error=str(e)
                if chosen in c.rows:idx=c.rows.index(chosen)
                next_scan=time.monotonic()+monitor.interval()
            h,w=stdscr.getmaxyx();count=len(c.rows);page=max(1,h-10)
            idx=lib.dm_cursor(idx,count,page,0);first=min(idx,max(first,idx-page+1))
            s=c.current();settings=c.conf
            screen=(h,w,idx,first,mode,message,audio_error,editing,edit,ctrl.warning,ctrl.focus_warning,
                    settings['target'],settings['paused'],settings['step'],settings['manual'],
                    settings['keys'].get('pause'),c.audio.used,tuple((k,c.groups[k][0].name,c.groups[k][0].volume,
                    c.groups[k][0].muted) for k in c.rows))
            if screen!=previous:
                previous=screen
                stdscr.erase()
                write(0,2,'DialMix   /   '+(tr('tui_paused') if settings['paused'] else tr('tui_active'))+'    ·    '+(c.audio.used or '—'),accent)
                write(2,2,display_name(settings['apps'].get(settings['target'],{}),tr('choose_app')),curses.A_BOLD)
                volume=min(100,s.volume) if s else 0
                width=min(54,max(5,w-22));amount=round(width*volume/100)
                write(3,2,'━'*amount+'·'*(width-amount)+(f'   {s.volume}%   '+(tr('muted') if s.muted else tr('sound')) if s else '   —'),accent)
                if mode:
                    lines=[tr('settings'),tr('tui_order')+'   '+(tr('manual_short') if settings['manual'] else tr('auto_short')),
                           tr('tui_step')+'   '+str(settings['step'])+'%',tr('tui_pause')+'   '+settings['keys'].get('pause','—'),
                           tr('tui_bind'),tr('language_key')+'    '+i18n.name(i18n.current),tr('tui_reset'),tr('tui_back')] if mode=='s' else [
                           tr('help'),tr('tui_choose'),tr('tui_level'),tr('tui_pages'),
                           tr('tui_move'),tr('tui_shortcuts'),tr('tui_help_back')]
                    for i,text in enumerate(lines):write(i+(5 if h>=17 else 1),2,text,accent if not i else 0)
                else:
                    write(5,2,(tr('manual') if settings['manual'] else tr('activity'))+'   ·   '+tr('step_short')+' '+str(settings['step'])+'%   ·   '+tr('app_count',count=count),curses.A_DIM)
                    for j,k in enumerate(c.rows[first:first+page],first):
                        row=c.groups[k][0]
                        name=display_name(settings['apps'][k])
                        text=f'{"●" if k==settings["target"] else " "} {j+1:>3}   {name[:max(5,w-26)]:<{max(5,w-26)}} {row.volume:3}% {"×" if row.muted else " "}'
                        write(6+j-first,1,text,curses.A_REVERSE if j==idx else 0)
                write(h-3,2,(editNames[editing]+'  '+edit+'▏' if editing else message or audio_error or ctrl.warning or ctrl.focus_warning),accent)
                write(h-2,2,tr('tui_controls'))
                write(h-1,2,tr('tui_footer'),accent)
                stdscr.noutrefresh();curses.doupdate()
            try:key=stdscr.get_wch()
            except curses.error:continue
            if isinstance(key,str) and not editing:key=key.lower()
            message=''
            try:
                if editing:
                    if key=='\x1b':editing=None
                    elif key in ('\n','\r',curses.KEY_ENTER):
                        task=editing;editing=None
                        if task=='number':c.move(selected,int(edit) if edit.isdecimal() else 0);idx=c.rows.index(selected)
                        elif task=='tui_confirm':
                            if edit=='yes':c.reset()
                        else:c.bind('pause' if task=='pause' else selected,edit)
                    elif key in ('\b','\x7f',curses.KEY_BACKSPACE):edit=edit[:-1]
                    elif isinstance(key,str) and key.isprintable() and len(edit)<32:edit+=key
                    continue
                if key=='q' or key=='\x1b' and not mode:break
                if key in ('s','h','\x1b'):mode='' if key in (mode,'\x1b') else key;continue
                if mode=='s':
                    if key=='l':
                        codes=i18n.languages
                        new=codes[(codes.index(i18n.current)+1)%len(codes)]
                        if i18n.override:i18n.override=new
                        else:c.change(language=new)
                    if key=='a':c.change(manual=not settings['manual'])
                    if key in ('+','-'):c.change(step=lib.dm_bound(settings['step']+(1 if key=='+' else -1),1,10))
                    if key in ('b','d') or key=='k' and count:
                        selected=c.rows[idx] if count else None
                        editing={'b':'pause','k':'shortcut','d':'tui_confirm'}[key];edit=''
                    continue
                if mode:continue
                if key==curses.KEY_MOUSE:
                    _,x,y,_,buttons=curses.getmouse()
                    if buttons & curses.BUTTON4_PRESSED:key=curses.KEY_UP
                    elif buttons & getattr(curses,'BUTTON5_PRESSED',0):key=curses.KEY_DOWN
                    elif buttons & (curses.BUTTON1_CLICKED|curses.BUTTON1_PRESSED):
                        if y==3:adjust('volume',lib.dm_bound(round(100*(x-2)/width),0,100))
                        if 6<=y<6+page and first+y-6<count:idx=first+y-6;key='\n'
                idx=lib.dm_cursor(idx,count,page,{curses.KEY_UP:1,curses.KEY_DOWN:2,curses.KEY_PPAGE:3,curses.KEY_NPAGE:4}.get(key,0))
                if key in ('\n','\r',curses.KEY_ENTER) and count:c.select(c.rows[idx])
                if key in (curses.KEY_RIGHT,curses.KEY_LEFT):adjust('volume',('+' if key==curses.KEY_RIGHT else '-')+str(settings['step']))
                if key=='m':adjust('toggle-mute')
                if key=='p':c.pause()
                if key=='r':next_scan=0
                if count and key in ('[',']','n') and settings['manual']:
                    selected=c.rows[idx]
                    if key=='n':editing='number';edit=''
                    else:c.move(selected,idx+(2 if key==']' else 0));idx=c.rows.index(selected)
            except Failure as e:message=str(e)
    finally:monitor.close();ctrl.close()

def service(c,command):
    from desktop import Controls
    lock=RUNTIME/'listener.lock';stop=RUNTIME/'stop'
    with lock.open('a') as f:
        try:fcntl.flock(f,fcntl.LOCK_EX|fcntl.LOCK_NB);active=False
        except BlockingIOError:active=True
        if command=='stop':
            if not active:raise Failure(tr('not_running'),3)
            stop.touch();return
        if active:raise Failure(tr('running'),5)
        if command=='start':
            fcntl.flock(f,fcntl.LOCK_UN)
            image=os.getenv('DIALMIX_IMAGE')
            command=[image,'--terminal','listen'] if image else [sys.executable,__file__,'listen']
            p=subprocess.Popen(command,stdin=subprocess.DEVNULL,stderr=subprocess.DEVNULL,stdout=subprocess.DEVNULL,start_new_session=True)
            for _ in range(40):
                time.sleep(.05)
                if p.poll() is not None:break
                try:fcntl.flock(f,fcntl.LOCK_EX|fcntl.LOCK_NB);fcntl.flock(f,fcntl.LOCK_UN)
                except BlockingIOError:return
            raise Failure(tr('startup_failed'))
        stop.unlink(missing_ok=True)
        ctrl=Controls(c)
        monitor=AudioWatch()
        deadline=0;last=''
        try:
            while not stop.exists():
                now=time.monotonic()
                ctrl.tick()
                i18n.activate(c.conf['language'])
                if monitor.changed() or now>=deadline:
                    try:
                        c.scan()
                        monitor.start(c.audio.used,now)
                    except Failure as e:
                        c.accept([])
                        if str(e)!=last:print(e,file=sys.stderr);last=str(e)
                    deadline=now+monitor.interval(True)
                if ctrl.warning and ctrl.warning!=last:print(ctrl.warning,file=sys.stderr);last=ctrl.warning
                ctrl.wait(.25)
        finally:
            monitor.close()
            ctrl.close()
            stop.unlink(missing_ok=True)

def help_text():
    print('DialMix 4.2   ·   '+tr('cli_usage')+'   dialmix [--lang ru|en] [command]')
    print(tr('cli_help'))
    for syntax,description in (
        ('list / refresh / status',tr('cli_list')),('select @ID',tr('cli_select')),
        ('volume 0..100 / +N / -N',tr('cli_volume')),('up / down',tr('cli_up')),
        ('mute / unmute / toggle-mute',tr('cli_mute')),('pause',tr('cli_pause')),
        ('order auto|manual|reset',tr('cli_order')),('move @ID N / step 1..10',tr('cli_move')),
        ('keys / bind @ID Ctrl+P / unbind @ID',tr('cli_keys')),
        ('listen / start / stop',tr('cli_listen')),('reset',tr('cli_reset')),
        ('language [ru|en]',tr('cli_language')),('--lang ru|en',tr('cli_temp')),
        ('--json',tr('cli_json')),('--human',tr('cli_readable')),('help / version',tr('cli_info'))):
        print(f'  {syntax:<37} {description}')

def main():
    args=sys.argv[1:]
    for i,token in enumerate(args):
        if token=='--lang' or token.startswith('--lang='):
            value=token.partition('=')[2] if '=' in token else (args[i+1] if i+1<len(args) else '')
            if value not in i18n.languages:
                load_profile()
                raise Failure(tr('language_bad'),2)
            i18n.override=value
            del args[i:i+(1 if '=' in token else 2)]
            break
    c,path=load_profile()
    if path:print(tr('config_saved')+' '+path,file=sys.stderr)
    machine='--json' in args
    pretty='--human' in args or sys.stdout.isatty()
    args=[x for x in args if x not in ('--json','--human')]
    if args and args[-1] in ('-h','--help'):help_text();return
    cmd=args.pop(0) if args else None
    if cmd=='language':
        if len(args)>1 or (args and args[0] not in i18n.languages):raise Failure(tr('language_bad'),2)
        if args:c.change(language=args[0])
        code=args[0] if args else i18n.current
        print(json.dumps({'language':code}) if machine else code)
        return
    params={'volume':['level'],'select':['app'],'step':['value'],'move':['app','position'],
            'order':['mode'],'bind':['app','shortcut'],'unbind':['app']}
    simple=(None,'list','status','refresh','mute','unmute','toggle-mute','pause','up','down','keys',
            'reset','listen','start','stop','help','version','--version')
    if cmd not in simple and cmd not in params:raise Failure(tr('unknown_command'),2)
    if len(args)!=len(params.get(cmd,())):raise Failure(tr('args_error'),2)
    if cmd in ('version','--version'):print('DialMix 4.2 Linux x86-64');return
    if cmd=='help':help_text();return
    if not cmd:
        if not sys.stdin.isatty() or not sys.stdout.isatty():raise Failure(tr('terminal_required'),2)
        curses.wrapper(tui,c)
    elif cmd in ('start','stop','listen'):service(c,cmd)
    else:
        a=SimpleNamespace(command=cmd,**dict(zip(params.get(cmd,()),args)))
        output(execute(c,a),machine,pretty,c)

if __name__=='__main__':
    try:main()
    except KeyboardInterrupt:pass
    except (Failure,OSError,curses.error) as e:
        print(i18n.readable(e) if not isinstance(e,curses.error) else tr('terminal_required'),file=sys.stderr)
        sys.exit(getattr(e,'code',4))
