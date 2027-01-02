import subprocess,sys,time
from PIL import ImageGrab
from pywinauto import mouse,keyboard,Desktop
exe,val,out=sys.argv[1:4]
n=0
pre=sys.argv[4] if len(sys.argv)>4 else ''
def shot(name):
    global n; time.sleep(1.5); im=ImageGrab.grab().convert('RGB'); im.save(f"{out}/{pre}{n:02d}_{name}.png"); n+=1; return im
p=subprocess.Popen([exe,val]); time.sleep(20)
keyboard.send_keys('{ENTER}'); time.sleep(3); keyboard.send_keys('{ESC}'); time.sleep(2)
shot('start')
def pink(kleur='pink'):
    return zoek(kleur,(340,375),(195,270))
def zoek(kleur,xs,ys):
    im=ImageGrab.grab().convert('RGB'); best=(0,0,0)
    for y in range(*ys):
        for x in range(*xs):
            r,g,b=im.getpixel((x,y))
            s=(r-g if r>b and b>g+10 else 0) if kleur=='pink' else (b-max(r,g))
            if s>best[0]: best=(s,x,y)
    print(kleur,best,flush=True); return best[1:]
def dump(t):
    try:
        for w in Desktop(backend='uia').windows(process=p.pid):
            print('==',t,w.window_text(),w.rectangle(),flush=True)
            for d in w.descendants():
                if d.element_info.control_type in('MenuItem','Spinner','CheckBox','ComboBox','Button','Edit') and d.window_text(): print('  ',d.element_info.control_type,d.window_text()[:50],d.rectangle(),flush=True)
    except Exception as e: print('dump',e,flush=True)

import win32api,win32con
def zoom(c,k):
    mouse.move(coords=c)
    win32api.keybd_event(win32con.VK_CONTROL,0,0,0)
    for _ in range(k):
        win32api.mouse_event(win32con.MOUSEEVENTF_WHEEL,0,0,120,0); time.sleep(.3)
    win32api.keybd_event(win32con.VK_CONTROL,0,win32con.KEYEVENTF_KEYUP,0)
c=zoek('pink',(300,430),(125,200)); zoom(c,4); shot('zoom')
def rclick():
    c=pink(); mouse.move(coords=(c[0]-40,c[1])); time.sleep(.5); mouse.move(coords=c); time.sleep(.7)
    mouse.press(button='right',coords=c); mouse.release(button='right',coords=c); time.sleep(1)
    return c

def press(c,b='left'):
    mouse.move(coords=c); time.sleep(.3); mouse.press(button=b,coords=c); time.sleep(.1); mouse.release(button=b,coords=c); time.sleep(.4)
from PIL import ImageChops
def veld(): return ImageGrab.grab().convert('RGB').crop((70,125,735,430))
def verschil(a,b): return sum(1 for q in ImageChops.difference(a,b).convert('L').getdata() if q>25)
mouse.click(coords=(46,468)); time.sleep(1); mouse.click(coords=(134,663)); time.sleep(1)
mouse.move(coords=(250,300)); time.sleep(.5); basis=veld(); raak=False
for y in range(192,272,3):
    c=zoek('pink',(345,372),(y,y+1))
    press(c); mouse.move(coords=(250,300)); time.sleep(.4)
    v=verschil(basis,veld()); print('klik',c,v,flush=True)
    if v>60: raak=True; break
print('gekozen',raak,flush=True); shot('gekozen')
def dialoog():
    for w in Desktop(backend='uia').windows(process=p.pid):
        for d in [w]+w.descendants(control_type='Window'):
            if 'arallel' in d.window_text(): return d
for k in range(3):
    press((300,250-3*k)); time.sleep(1); d=dialoog()
    if d: break
shot('dialoog')
if d:
    sp=sorted(d.descendants(control_type='Spinner'),key=lambda e:e.rectangle().top)
    cb=sorted(d.descendants(control_type='ComboBox'),key=lambda e:e.rectangle().top)
    print([ (e.element_info.control_type,e.window_text(),str(e.rectangle())) for e in sp+cb],flush=True)
    for e in sp[-2:]:
        r=e.rectangle(); mouse.click(coords=(r.left+20,(r.top+r.bottom)//2)); keyboard.send_keys('^a5{TAB}'); time.sleep(.4)
    r=cb[-1].rectangle(); mouse.click(coords=(r.left+20,(r.top+r.bottom)//2)); time.sleep(.5); keyboard.send_keys('{DOWN}{ENTER}'); shot('ingevuld')
    keyboard.send_keys('{ENTER}'); time.sleep(3); shot('nieuwe_curve')
    keyboard.send_keys('{ESC}'); time.sleep(1); na=veld()
    # zoek de nieuwe curve via verschil met de uitgangssituatie
    px=[]
    df=ImageChops.difference(basis,na).convert('L')
    for y in range(75,150,3):
        xs=[x for x in range(150,290) if df.getpixel((x,y))>40]
        if xs: px.append((70+xs[0],125+y)); px.append((70+xs[0]+1,125+y))
    print('nieuwe curve',px[:6],flush=True)
    def menu_open():
        for m in Desktop(backend='uia').windows(process=p.pid):
            for e in m.descendants(control_type='MenuItem'):
                if e.window_text() in('Parallelle curve','Punt op kruising met'): return True
    for c in px:
        press(c,'right'); time.sleep(.7)
        if menu_open(): print('menu',c,flush=True); break
        keyboard.send_keys('{ESC}'); time.sleep(.3)
    shot('menu_na')
    keyboard.send_keys('{UP}{RIGHT}'); time.sleep(.3); keyboard.send_keys('{UP}'); shot('curve_kiezen')
    keyboard.send_keys('{ENTER}'); time.sleep(3); shot('kruispunt_curve')
    press((250,350)); time.sleep(1); shot('leeg')
    ok=False
    import ctypes
    def popup():
        w=win32gui.WindowFromPoint((cx+15,cy+12)); r=win32gui.GetWindowRect(win32gui.GetAncestor(w,2)); return r[2]-r[0]<500, r
    import win32gui
    for yy in range(200,285,2):
        im=ImageGrab.grab().convert('RGB')
        xs=[x for x in range(270,325) if sum(im.getpixel((x,yy)))<690]
        if not xs: continue
        x0=min(xs,key=lambda q:sum(im.getpixel((q,yy))))
        for x in (x0,x0+1,x0-1):
            cx,cy=x,yy
            press((x,yy),'right'); time.sleep(.5)
            o,r=popup()
            if o and r[3]-r[1]>45: ok=True; print('popup',x,yy,r,flush=True); break
            keyboard.send_keys('{ESC}'); time.sleep(.2)
        if ok: break
    print('deelcurvemenu',ok,flush=True)
    shot('deelmenu0'); keyboard.send_keys('{UP}{RIGHT}'); shot('deelmenu')
    keyboard.send_keys('{ENTER}'); time.sleep(2); shot('opties_na')
    d=dialoog()
    if d:
        sp=sorted(d.descendants(control_type='Spinner'),key=lambda e:e.rectangle().top); r=sp[-1].rectangle()
        mouse.click(coords=(r.left+20,(r.top+r.bottom)//2)); keyboard.send_keys('^a8{TAB}{ENTER}'); time.sleep(3); shot('langer')
keyboard.send_keys('{ESC}{ESC}'); time.sleep(1)
keyboard.send_keys('^s'); time.sleep(3); shot('opgeslagen')
print("alive",p.poll(),flush=True); p.kill()
import shutil; shutil.copy(val,out+'/gui_na'+pre+'.val')
