import subprocess,sys,time
from PIL import ImageGrab
from pywinauto import mouse,keyboard
exe,val,out=sys.argv[1:4]
n=0
def shot(name):
    global n; time.sleep(1.5); im=ImageGrab.grab().convert('RGB'); im.save(f"{out}/{n:02d}_{name}.png"); n+=1; return im
p=subprocess.Popen([exe,val]); time.sleep(20)
keyboard.send_keys('{ENTER}'); time.sleep(3)
im=shot('start')
if im.getpixel((590,345))!=(255,255,255): pass
def pink(im):
    best=None
    for y in range(150,440):
        for x in range(70,735):
            r,g,b=im.getpixel((x,y))
            s=r-g if r>200 and b>100 and b<r else 0
            if best is None or s>best[0]: best=(s,x,y)
    print(best,flush=True); return best[1:]
c=pink(im)
mouse.move(coords=c); shot('hover')
mouse.click(button='right',coords=c); shot('menu')
keyboard.send_keys('{UP}'); shot('menu_up')
keyboard.send_keys('{RIGHT}'); shot('submenu')
keyboard.send_keys('{ENTER}'); time.sleep(3); shot('na_kruispunt')
c=pink(ImageGrab.grab().convert('RGB'))
mouse.click(button='right',coords=c); time.sleep(1)
keyboard.send_keys('{DOWN}{ENTER}'); time.sleep(2); shot('opties')
keyboard.send_keys('{ESC}'); time.sleep(1)
for y in (283,468):
    mouse.click(coords=(46,y)); shot(f'tb{y}'); keyboard.send_keys('{ESC}'); time.sleep(.5)
keyboard.send_keys('^s'); time.sleep(3); shot('opgeslagen')
print("alive",p.poll(),flush=True); p.kill()
import shutil; shutil.copy(val,out+'/gui_na.val')
