import sys,time,os
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from shot import shot
from PIL import Image, ImageChops
def diff(a,b):
    A=Image.open(a).convert('L').resize((90,50)); B=Image.open(b).convert('L').resize((90,50))
    d=ImageChops.difference(A,B); return sum(d.getdata())/(90*50)
ref=sys.argv[1]; timeout=float(sys.argv[2]); tmp=os.path.join(os.environ.get('QBASE', os.path.expanduser('~/work/tmp/dos-test-qemu')), 'work/_w.png')
t=time.time()
while time.time()-t<timeout:
    try: shot(tmp)
    except Exception: time.sleep(1); continue
    if diff(tmp,ref)<3: print('match',ref); sys.exit(0)
    time.sleep(1.5)
print('TIMEOUT',ref); sys.exit(1)
