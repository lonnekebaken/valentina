
import subprocess,sys,time
from PIL import ImageGrab
exe,val,out=sys.argv[1:4]
def shot(n): ImageGrab.grab().save(f"{out}/{n}.png")
p=subprocess.Popen([exe,val])
for i in range(4):
    time.sleep(8); shot(f"s{i}")
print("alive",p.poll()); p.kill()
