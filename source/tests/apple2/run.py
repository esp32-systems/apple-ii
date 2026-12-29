# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      run.py
#       Purpose :   Check disks of each kind, the hard disk card, turbo, and the IIc's mouse.
#       Date :      26th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       python3 run.py      It needs build/roms/apple-ii. The disks are made here : nothing else is needed.
#
# *******************************************************************************************
# *******************************************************************************************

import os,random,shutil,struct,subprocess,sys,tempfile,time
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE,"../../..")
PROGRAM = os.path.join(ROOT,"build/apple2")
ROMS = os.path.join(ROOT,"build/roms")
WHERE = 0x6000                                                                  # Where what is found out is left
random.seed(1)
wrong = 0

def Check(name,ok,why = ""):
    global wrong
    wrong += not ok
    print("{0:<56} {1} {2}".format(name,"ok" if ok else "WRONG","" if ok else why))

def Storage():
    storage = tempfile.mkdtemp()
    shutil.copytree(os.path.join(ROMS,"apple-ii"),os.path.join(storage,"systems","roms","apple-ii"),dirs_exist_ok = True)
    return storage

def Run(storage,frames,*options):
    dump = os.path.join(storage,"dump")
    subprocess.run([PROGRAM,"-storage",storage,"-headless","-speed","0","-frames",str(frames),"-dump",dump,*options],check = True,
                   stdout = subprocess.DEVNULL,stderr = subprocess.DEVNULL,env = dict(os.environ,SDL_AUDIODRIVER = "dummy"))
    return open(dump,"rb").read()

def BASIC(model,program,*options,storage = None,frames = 1500):
    text = "".join("{0} {1}\\n".format(10 * i + 10,l) for i,l in enumerate(program))
    return Run(storage or Storage(),frames,"-model",model,"-type",text + "RUN\\n",*options)[WHERE:WHERE + 16]

# *******************************************************************************************
#
#                                         Disks
#
# *******************************************************************************************

CODES = bytes.fromhex("96979A9B9D9E9FA6A7ABACADAEAFB2B3B4B5B6B7B9BABBBCBDBEBFCBCDCECFD3D6D7D9DADBDCDDDEDFE5E6E7E9EAEBECEDEEEFF2F3F4F5F6F7F9FAFBFCFDFEFF")
DOS = (0,7,14,6,13,5,12,4,11,3,10,2,9,1,8,15)
PRODOS = (0,8,1,9,2,10,3,11,4,12,5,13,6,14,7,15)

#
#       The disk's ROM reads as many sectors as the first says. This has four, and copies the last to where it is looked for. (A
#       IIc's gives up before it has read 16 that are one after another.)
#
def Track0():
    sectors = [ bytes(random.randrange(256) for _ in range(256)) for _ in range(16) ]
    code = bytes([ 4 ]) + bytes.fromhex("A200BD000B9D0060E8D0F74C0C08")
    sectors[0] = code.ljust(256,b"\0")
    return sectors                                                              # In the order that they are in on the disk

def InOrder(sectors,order):
    d = bytearray(143360)
    for s in range(16): d[order[s] * 256:order[s] * 256 + 256] = sectors[s]
    return bytes(d)

def Bits(sectors):
    By = lambda l : "".join(format(x,"08b") for x in l)
    Four = lambda x : [ x >> 1 | 0xAA,x | 0xAA ]
    sync = "1111111100"
    bits = sync * 40
    for s in range(16):
        p,a,last,out = sectors[s],[ 0 ] * 342,0,[]
        for i in range(256): a[86 + i] = p[i] >> 2;a[i % 86] |= ((p[i] & 1) << 1 | (p[i] >> 1) & 1) << (i // 86 * 2)
        for x in a: out.append(CODES[x ^ last]);last = x
        bits += By([ 0xD5,0xAA,0x96 ] + Four(254) + Four(0) + Four(s) + Four(254 ^ s) + [ 0xDE,0xAA,0xEB ]) + sync * 6
        bits += By([ 0xD5,0xAA,0xAD ] + out + [ CODES[last],0xDE,0xAA,0xEB ]) + sync * 16
    return bits

def Woz(sectors,isOld):
    bits = Bits(sectors)
    packed = bytes(int(bits[i:i + 8].ljust(8,"0"),2) for i in range(0,len(bits),8))
    info = bytes([ 1 if isOld else 2,1,0,0,0 ]) + b"test".ljust(32) + bytes([ 1,1,32 ]) + bytes(20)
    if isOld: tracks = packed.ljust(6646,b"\0") + struct.pack("<HHHBBH",len(packed),len(bits),0xFFFF,0,0,0)
    else: tracks = struct.pack("<HHI",3,13,len(bits)).ljust(1280,b"\0") + packed.ljust(13 * 512,b"\0")
    return (b"WOZ1" if isOld else b"WOZ2") + b"\xFF\n\r\n\0\0\0\0INFO" + struct.pack("<I",60) + info + b"TMAP" + struct.pack("<I",160) + \
           bytes([ 0,0 ]).ljust(160,b"\xFF") + b"TRKS" + struct.pack("<I",len(tracks)) + tracks

def Image(data,kind):
    return (b"2IMGtest" + struct.pack("<HHIIIII",64,1,kind,0,len(data) // 512,64,len(data))).ljust(64,b"\0") + data

def Disks(model):
    results,storage = [],Storage()
    sectors = Track0()
    kinds = { "x.do":InOrder(sectors,DOS),"x.po":InOrder(sectors,PRODOS),"x.woz":Woz(sectors,False),"y.woz":Woz(sectors,True),
              "x.2mg":Image(InOrder(sectors,PRODOS),1),"y.2mg":Image(InOrder(sectors,DOS),0) }
    for name,data in kinds.items():
        file = os.path.join(storage,name)
        open(file,"wb").write(data)
        results.append((model + " : it starts " + name,Run(storage,900,"-model",model,"-load",file)[WHERE:WHERE + 256] == sectors[3],""))
    return results

def Hard(model):
    results,storage = [],Storage()
    blocks = [ bytes(random.randrange(256) for _ in range(512)) for _ in range(1600) ]
    blocks[0] = (b"\x01" + bytes.fromhex("A200BD00089D0060E8D0F74C0C08") + b"started").ljust(512,b"\0")
    first,second = os.path.join(storage,"a.hdv"),os.path.join(storage,"b.2mg")
    open(first,"wb").write(b"".join(blocks))
    open(second,"wb").write(Image(b"".join(blocks[1:]),1))
    results.append((model + " : the hard disk starts",b"started" in Run(storage,300,"-model",model,"-h1","/a.hdv")[WHERE:WHERE + 256],""))
    #
    #       As a second, it doesn't start, so BASIC can use it. Copy its block 1000 to 1100, then ask for one that isn't there.
    #
    program = [ "POKE 66,1:POKE 67,240:POKE 68,0:POKE 69,64:POKE 70,232:POKE 71,3:CALL 51008:POKE 24576,PEEK(49392)",
                "POKE 66,2:POKE 70,76:POKE 71,4:CALL 51008:POKE 24577,PEEK(49392)",
                "POKE 66,1:POKE 70,100:POKE 71,6:CALL 51008:POKE 24578,PEEK(49392)","POKE 67,112:POKE 70,0:POKE 71,0:CALL 51008:POKE 24579,PEEK(49392)",
                "POKE 66,0:POKE 67,240:CALL 51008:POKE 24580,PEEK(49393):POKE 24581,PEEK(49394)" ]
    got = BASIC(model,program,"-h2","/b.2mg",storage = storage)
    after = open(second,"rb").read()[64:]
    results.append((model + " : its mistakes, and how big it is",got[:6] == bytes([ 0,0,0x27,0x28,1599 & 255,1599 >> 8 ]),got[:6].hex()))
    results.append((model + " : a block is read, and another written",after[1100 * 512:1101 * 512] == blocks[1001] and after[:1100 * 512] == b"".join(blocks[1:1101]),""))
    return results

# *******************************************************************************************
#
#                                         The rest
#
# *******************************************************************************************

def Turbo(model):
    program = [ "FOR I=0 TO 255:POKE 24576,I:NEXT:J=J+1:POKE 24577,J:GOTO 10" ]
    count = [ d[0] + d[1] * 256 for d in (BASIC(model,program,"-speed","1",*o,frames = 600) for o in ((),("-turbo",))) ]
    return [ (model + " : turbo does more in as many frames",count[0] > 50 and count[1] > count[0] * 2,str(count)) ]

def Mouse():
    storage,port = Storage(),7431
    text = '10 PR#4:PRINT CHR$(1):PR#0\\n20 IN#4:INPUT "";X,Y,B:IN#0:POKE 24576,X:POKE 24577,Y:POKE 24578,B:GOTO 20\\nRUN\\n'
    dump = os.path.join(storage,"dump")
    p = subprocess.Popen([PROGRAM,"-storage",storage,"-headless","-model","iic","-control",str(port),"-type",text,"-frames","1000","-dump",dump],
                         stdout = subprocess.DEVNULL,stderr = subprocess.DEVNULL,env = dict(os.environ,SDL_AUDIODRIVER = "dummy"))
    control = os.path.join(ROOT,"source/scripts/control.py")
    time.sleep(11)
    for move in (("90","0"),("0","70"),("-20","-30","press")):
        subprocess.run([sys.executable,control,"--port","tcp:localhost:{0}".format(port),"mouse",*move],stdout = subprocess.DEVNULL)
        time.sleep(0.5)
    p.wait()
    got = open(dump,"rb").read()[WHERE:WHERE + 3]
    return [ ("iic : its ROM follows the mouse",got == bytes([ 70,40,1 ]),got.hex()) ]

if not os.path.exists(os.path.join(ROMS,"apple-ii/a2c.128")): print("There are no ROMs, so nothing was checked");sys.exit(0)

with ThreadPoolExecutor(6) as pool:
    jobs = [ pool.submit(Disks,m) for m in ("ii+","iie","enhanced","iic") ] + [ pool.submit(Hard,m) for m in ("ii+","iie","enhanced") ]
    jobs += [ pool.submit(Mouse) ] + [ pool.submit(Turbo,m) for m in ("ii+","enhanced") ]
    for j in jobs:
        for r in j.result(): Check(*r)
print("{0} wrong".format(wrong))
sys.exit(1 if wrong else 0)
