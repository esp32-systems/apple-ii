#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      getroms.py
#       Purpose :   Finds the Apple's ROMs in a zip file or a directory, whatever they are called.
#       Date :      25th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       python3 getroms.py <zip file or directory> [directory]
#
#       The second is build/roms/apple2 if not given, where the PC's emulator looks as well as in
#       /roms/apple2 on its storage. "control.py roms" sends them from there to the SD card. They are
#       known by their SHA-256. Any that aren't there are listed. See documents/roms.md.
#
import hashlib,os,sys,zipfile

TARGET = os.path.join(os.path.dirname(os.path.abspath(__file__)),"../../build/roms/apple2")
MOST = 131072                                                                   # Bigger files aren't looked at
ROMS = {                                                                        # Their SHA-256s
    "66f86b1161e2c91328755466a286523cdf7c37e155f2a3418c59768cf0733560":"mos320.ic24",
    "2d9fea69017864f6962704481829f95fee08446c8c3a13826d5d4e44000ac9de":"os12.rom",
    "45bd55dc0f6f0f8f1fe9e2481de7def206565eec8f600ba3068b849ca4132079":"basic2.rom",
    "421241c9c2d7a85be59ab388bb4d43c75df43b9c7d2b5a30ea5a3e97fc72d538":"bpos2.ic71",
    "964c9ab33650b9429dd3eb513150b3110c607e0344f90d00ffaa546f982f66db":"ddfs223.rom",
    "9c0cfd34b87ff053df40f5989569dc7083d3dbe55708173cf5107f0ea07ca4fd":"saa5050",
}
NEEDED = "saa5050"                                                         # The others are for some models only

def Files(source):
    if os.path.isdir(source):
        for directory,_,names in os.walk(source):
            for name in names:
                path = os.path.join(directory,name)
                if os.path.isfile(path) and os.path.getsize(path) <= MOST: yield open(path,"rb").read()
    else:
        with zipfile.ZipFile(source) as z:
            for i in z.infolist():
                if i.file_size <= MOST: yield z.read(i)

if len(sys.argv) < 2: sys.exit("getroms.py <zip file or directory> [directory]")
target = sys.argv[2] if len(sys.argv) > 2 else TARGET
os.makedirs(target,exist_ok = True)
found = set()
for data in Files(sys.argv[1]):
    name = ROMS.get(hashlib.sha256(data).hexdigest())
    if name is None: continue
    with open(os.path.join(target,name),"wb") as f: f.write(data)
    found.add(name)
for name in sorted(set(ROMS.values()) - found): print(name,"isn't there")
print("{0} of {1} ROMs, in {2}".format(len(found),len(ROMS),target))
sys.exit(NEEDED not in found)
