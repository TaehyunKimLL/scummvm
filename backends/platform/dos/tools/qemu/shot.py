import socket,sys,time,subprocess,os
sock=os.path.join(os.environ.get('QBASE', os.path.expanduser('~/work/tmp/dos-test-qemu')), 'work/mon.sock')
def mon(cmd,wait=0.5):
    s=socket.socket(socket.AF_UNIX); s.connect(sock); s.settimeout(2)
    try: s.recv(4096)
    except Exception: pass
    s.sendall((cmd+'\n').encode()); time.sleep(wait)
    try: out=s.recv(65536)
    except Exception: out=b''
    s.close(); return out.decode(errors='ignore')
def shot(png):
    ppm=png.replace('.png','.ppm'); mon('screendump '+ppm,1.0)
    from PIL import Image
    Image.open(ppm).save(png); os.remove(ppm)
def keys(text):
    m={' ':'spc','\n':'ret','.':'dot','\\':'backslash','/':'slash','-':'minus','=':'equal',':':'shift-semicolon',',':'comma','_':'shift-minus','>':'shift-dot','<':'shift-comma','%':'shift-5','*':'shift-8','"':'shift-apostrophe','+':'shift-equal','~':'shift-grave_accent'}
    for ch in text:
        k=m.get(ch, ch.lower() if ch.isalnum() else None)
        if ch.isupper(): k='shift-'+ch.lower()
        mon('sendkey '+k,0.08)
if __name__=='__main__':
    a=sys.argv[1]
    if a=='shot': shot(sys.argv[2])
    elif a=='keys': keys(sys.argv[2].replace('\\n','\n'))
    elif a=='raw': print(mon(' '.join(sys.argv[2:])))
