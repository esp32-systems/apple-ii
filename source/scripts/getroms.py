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
#       The second is build/roms/apple-ii if not given, where the PC's emulator looks as well as in
#       /systems/roms/apple-ii on its storage. "control.py roms" sends them from there to the SD card. They are
#       known by their SHA-256. Any that aren't there are listed. See documents/roms.md.
#
import hashlib,os,sys,zipfile

TARGET = os.path.join(os.path.dirname(os.path.abspath(__file__)),"../../build/roms/apple-ii")
MOST = 131072                                                                   # Bigger files aren't looked at
ROMS = {                                                                        # Their SHA-256s
    "3a5137fa95b0a2e4a60a975a97d04abd89425295ee352aa17a3da348764d4f27":"341-0001-00.e0",
    "0ec63e5737b33f133166a3d55ed28a367a671f03960d9d57fb8598a9de6a437b":"341-0002-00.e8",
    "2ba5e31366045e5f03255f147550112a5974e3a36ed21ce585917f7c5be12869":"341-0003-00.f0",
    "882db0fbe15c7cfe395fe41451c759c4a21c09ff8fa161473c549fbce7733964":"341-0004-00.f8",
    "b45168834f01e11ae2cc35fc6bef153e5a13c180503c6533dff111558099df4d":"341-0011.d0",
    "468d36201974ecbe22efd9164f0ead1abab00b33f1a480da525502964641f444":"341-0012.d8",
    "2814de134e79213eddb6d7d7a18cba105e120a08e77c9767c46d6fc3cfcc593d":"341-0013.e0",
    "6848707531d7a8934a58e743483e4ebc74bf2ded0229b42533fa20cb89ed1a23":"341-0014.e8",
    "220fb70bac6839c98901cd542c3c1fbd7145d0bb9423ea8fcc8af0f16ec47d75":"341-0015.f0",
    "29465303e7844fa56a8c846d0565e45f5ee082f98f2ccf1b261de4a7e902201b":"341-0020-00.f8",
    "08f5d22230481019844492dde0a29a018cb193712a9e4a43770a3870608f28de":"341-0036.chr",
    "f119063639c04770ea4a8e6515304560c348ca9bd10da4055623efbbdc198c65":"342-0135-b.64",
    "ca06c6e6921d5709538fb1a60d3ecbb4623f13c69fca828985963753c95b6285":"342-0134-a.64",
    "0d54ff735c060c55d54b8a22d0112af78a6465ce9c9aae4a865d207e5c8ff1e7":"342-0133-a.chr",
    "f5255e59b335e738a53e768cb04401738289642fbce5e4229d08d67f9eb3a246":"342-0304-a.e10",
    "3ccfd0bf9f2c87b4555cf6763be14aab0a725339195ac3465afa586037a646be":"342-0303-a.e8",
    "52c3b87900ac939f6525402cab1ccfd8f8259290fc6df54da48fb4c98ae3ed0f":"342-0265-a.chr",
    "3ca1c8a27bf111aa0f4dc9372c5e6404457adb9a458ce32ae4b03a7e989e0c76":"a2c.128",
    "52c3b87900ac939f6525402cab1ccfd8f8259290fc6df54da48fb4c98ae3ed0f":"341-0265-a.chr",
    "de1e3e035878bab43d0af8fe38f5839c527e9548647036598ee6fe7ec74d2a7d":"341-0027-a.p5",
}
SAME = { "341-0265-a.chr":"342-0265-a.chr" }                                    # One ROM, with two names
MODELS = {                                                                      # What each needs
    "ii":["341-0001-00.e0","341-0002-00.e8","341-0003-00.f0","341-0004-00.f8","341-0036.chr","341-0027-a.p5"],
    "ii+":["341-0011.d0","341-0012.d8","341-0013.e0","341-0014.e8","341-0015.f0","341-0020-00.f8","341-0036.chr","341-0027-a.p5"],
    "iie":["342-0135-b.64","342-0134-a.64","342-0133-a.chr","341-0027-a.p5"],
    "enhanced":["342-0304-a.e10","342-0303-a.e8","342-0265-a.chr","341-0027-a.p5"],
    "iic":["a2c.128","341-0265-a.chr"],
}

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
    for n in [name] + ([SAME[name]] if name in SAME else []):
        with open(os.path.join(target,n),"wb") as f: f.write(data)
        found.add(n)
everything = set(ROMS.values()) | set(SAME.values())
for name in sorted(everything - found): print(name,"isn't there")
print("{0} of {1} ROMs, in {2}".format(len(found),len(everything),target))
ready = [m for m in MODELS if set(MODELS[m]) <= found]
print("The models that can be used :"," ".join(ready) or "none")
sys.exit(len(ready) == 0)
