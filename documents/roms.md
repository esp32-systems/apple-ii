# The ROMs

They aren't included, as they are copyright and aren't free to publish.

**Put them in `/systems/roms/apple-ii` on the SD card.** On a PC that is `roms/apple-ii`, in the directory that the program is in, or `build/roms/apple-ii` if you built it yourself.

**Only those of the model that you choose have to be there.** If a model's ROMs are missing, the menu passes over it and says which files it needs. The names are those that MAME uses.

| Model | Files |
| --- | --- |
| II | `341-0001-00.e0` `341-0002-00.e8` `341-0003-00.f0` `341-0004-00.f8` (Integer BASIC and the Monitor), `341-0036.chr` (characters) |
| II Plus | `341-0011.d0` `341-0012.d8` `341-0013.e0` `341-0014.e8` `341-0015.f0` `341-0020-00.f8` (Applesoft and the Monitor), `341-0036.chr` |
| IIe | `342-0135-b.64` `342-0134-a.64`, `342-0133-a.chr` |
| IIe Enhanced | `342-0304-a.e10` `342-0303-a.e8`, `342-0265-a.chr` |
| IIc | `a2c.128`, `341-0265-a.chr` |
| All but the IIc | `341-0027-a.p5`, the disk controller's |

`341-0265-a.chr` and `342-0265-a.chr` are the same.

## Where to get them

There is no official place to download them. They can be read from the chips of a machine that you own, with an EPROM reader.

`source/scripts/getroms.py` finds them in a zip file or a directory, whatever they are called :

```
python3 source/scripts/getroms.py <zip file or directory>
```

## Their SHA-256s

These are of the files that it was tested with. They weren't compared with any from an official source, as there is none.

| | |
| --- | --- |
| `341-0001-00.e0` | `3a5137fa95b0a2e4a60a975a97d04abd89425295ee352aa17a3da348764d4f27` |
| `341-0002-00.e8` | `0ec63e5737b33f133166a3d55ed28a367a671f03960d9d57fb8598a9de6a437b` |
| `341-0003-00.f0` | `2ba5e31366045e5f03255f147550112a5974e3a36ed21ce585917f7c5be12869` |
| `341-0004-00.f8` | `882db0fbe15c7cfe395fe41451c759c4a21c09ff8fa161473c549fbce7733964` |
| `341-0011.d0` | `b45168834f01e11ae2cc35fc6bef153e5a13c180503c6533dff111558099df4d` |
| `341-0012.d8` | `468d36201974ecbe22efd9164f0ead1abab00b33f1a480da525502964641f444` |
| `341-0013.e0` | `2814de134e79213eddb6d7d7a18cba105e120a08e77c9767c46d6fc3cfcc593d` |
| `341-0014.e8` | `6848707531d7a8934a58e743483e4ebc74bf2ded0229b42533fa20cb89ed1a23` |
| `341-0015.f0` | `220fb70bac6839c98901cd542c3c1fbd7145d0bb9423ea8fcc8af0f16ec47d75` |
| `341-0020-00.f8` | `29465303e7844fa56a8c846d0565e45f5ee082f98f2ccf1b261de4a7e902201b` |
| `341-0036.chr` | `08f5d22230481019844492dde0a29a018cb193712a9e4a43770a3870608f28de` |
| `342-0135-b.64` | `f119063639c04770ea4a8e6515304560c348ca9bd10da4055623efbbdc198c65` |
| `342-0134-a.64` | `ca06c6e6921d5709538fb1a60d3ecbb4623f13c69fca828985963753c95b6285` |
| `342-0133-a.chr` | `0d54ff735c060c55d54b8a22d0112af78a6465ce9c9aae4a865d207e5c8ff1e7` |
| `342-0304-a.e10` | `f5255e59b335e738a53e768cb04401738289642fbce5e4229d08d67f9eb3a246` |
| `342-0303-a.e8` | `3ccfd0bf9f2c87b4555cf6763be14aab0a725339195ac3465afa586037a646be` |
| `342-0265-a.chr` | `52c3b87900ac939f6525402cab1ccfd8f8259290fc6df54da48fb4c98ae3ed0f` |
| `a2c.128` | `3ca1c8a27bf111aa0f4dc9372c5e6404457adb9a458ce32ae4b03a7e989e0c76` |
| `341-0265-a.chr` | `52c3b87900ac939f6525402cab1ccfd8f8259290fc6df54da48fb4c98ae3ed0f` |
| `341-0027-a.p5` | `de1e3e035878bab43d0af8fe38f5839c527e9548647036598ee6fe7ec74d2a7d` |
