import subprocess,sys,time
from PIL import ImageGrab
from pywinauto import mouse,keyboard,Desktop
exe,val,out=sys.argv[1:4]
n=0
def shot(name):
    global n; time.sleep(1.5); im=ImageGrab.grab().convert('RGB'); im.save(f"{out}/{n:02d}_{name}.png"); n+=1; return im
p=subprocess.Popen([exe,val]); time.sleep(20)
keyboard.send_keys('{ENTER}'); time.sleep(3); keyboard.send_keys('{ESC}'); time.sleep(2)
shot('start')
def pink(kleur='pink'):
    im=ImageGrab.grab().convert('RGB'); best=(0,0,0)
    for y in range(125,430):
        for x in range(70,735):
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
c=pink(); zoom(c,4); shot('zoom')
def rclick():
    c=pink(); mouse.move(coords=(c[0]-40,c[1])); time.sleep(.5); mouse.move(coords=c); time.sleep(.7)
    mouse.press(button='right',coords=c); mouse.release(button='right',coords=c); time.sleep(1)
    return c
rclick(); shot('menu')
keyboard.send_keys('{UP}{RIGHT}'); shot('submenu')
keyboard.send_keys('{ENTER}'); time.sleep(3); shot('na_kruispunt')
rclick(); keyboard.send_keys('{DOWN}{ENTER}'); time.sleep(2); shot('opties')
keyboard.send_keys('{ESC}'); time.sleep(1)
mouse.click(coords=(46,468)); time.sleep(1); mouse.click(coords=(134,663)); time.sleep(1)
c=pink(); mouse.move(coords=(c[0]-40,c[1])); time.sleep(.5); mouse.move(coords=c); time.sleep(.7); mouse.click(coords=c); shot('gereedschap')
c2=(c[0]-60,c[1]+5)
mouse.move(coords=c2); shot('voorbeeld')
mouse.click(coords=c2); time.sleep(1); shot('klik1')
mouse.click(coords=c2); time.sleep(1); shot('dialoog')
for w in Desktop(backend='uia').windows(process=p.pid):
    for d in [w]+w.children():
        print('win',d.window_text(),d.element_info.control_type,d.rectangle(),flush=True)
        if d.element_info.control_type=='Window' and 'arallel' in d.window_text():
            for e in d.descendants():
                if e.element_info.control_type in('Spinner','CheckBox','ComboBox','Button','Edit'): print('  ',e.element_info.control_type,e.element_info.automation_id[-40:],e.window_text()[:40],e.rectangle(),flush=True)
keyboard.send_keys('{ENTER}'); time.sleep(3); shot('nieuwe_curve')
keyboard.send_keys('{ESC}{ESC}'); time.sleep(1)
keyboard.send_keys('^s'); time.sleep(3); shot('opgeslagen')
print("alive",p.poll(),flush=True); p.kill()
import shutil; shutil.copy(val,out+'/gui_na.val')
