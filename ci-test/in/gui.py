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
c=pink()
mouse.move(coords=c); shot('hover')
mouse.click(button='right',coords=c); shot('menu')
keyboard.send_keys('{UP}'); shot('menu_up')
keyboard.send_keys('{RIGHT}'); shot('submenu')
keyboard.send_keys('{ENTER}'); time.sleep(3); shot('na_kruispunt')
c=pink()
mouse.click(button='right',coords=c); time.sleep(1)
keyboard.send_keys('{DOWN}{ENTER}'); time.sleep(2); shot('opties')
keyboard.send_keys('{ESC}'); time.sleep(1)
mouse.click(coords=(46,468)); time.sleep(1); mouse.click(coords=(134,663)); time.sleep(1)
c=pink(); mouse.move(coords=c); time.sleep(.5); mouse.click(coords=c); shot('gereedschap')
mouse.move(coords=(c[0]-30,c[1]+5)); shot('voorbeeld')
mouse.click(coords=(c[0]-30,c[1]+5)); shot('dialoog'); dump('dialoog')
keyboard.send_keys('{ENTER}'); time.sleep(3); shot('nieuwe_curve')
keyboard.send_keys('{ESC}{ESC}'); time.sleep(1)
keyboard.send_keys('^s'); time.sleep(3); shot('opgeslagen')
print("alive",p.poll(),flush=True); p.kill()
import shutil; shutil.copy(val,out+'/gui_na.val')
