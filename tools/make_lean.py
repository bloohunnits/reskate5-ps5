#!/usr/bin/env python3
"""The lean app from the last release: our start program without PC5's library and its pictures and sounds, no Steam stand-in of PC5's; our own starter and the newest loader."""
import zipfile, pathlib, sys
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]/'tools')); import slim
R = pathlib.Path(__file__).resolve().parents[1]; A = "PPSA99224/"; old = zipfile.ZipFile(R/"release/out/PPSA99224-0.4.0.zip"); out = R/"setup/out/PPSA99224-lean.zip"
L = R/"setup/out/lean-files"
own = {A+"eboot.bin": R/"setup/out/lean/eboot.bin", **{A+"pc5/reskate/"+str(f.relative_to(L)): f for f in L.rglob("*") if f.is_file() and f.name != ".DS_Store"}}
def drop(n):
    n = n[len(A):]
    # i386-windows, syswow64 and mesa-zink STAY: a 64-bit mod can ask for a 32-bit or OpenGL program of the game's folder, which is then started in the game's place
    return n.startswith(("pc5/sounds/", "pc5/forwarder/")) or n.startswith("pc5/steam/") or slim.drop(n)
k = g = sz = was = 0
with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED, compresslevel=6) as z:
    for i in old.infolist():
        was += i.file_size
        if drop(i.filename): g += 1; continue
        b = own[i.filename].read_bytes() if i.filename in own else old.read(i); b = slim.strip(b) if i.filename[len(A):].startswith(slim.WIN) and not i.filename.endswith('/ntdll.dll') else b; z.writestr(i, b, compress_type=i.compress_type); k += 1; sz += len(b)
with zipfile.ZipFile(out, "a", zipfile.ZIP_DEFLATED, compresslevel=6) as z:
    for x in sorted(own.keys() - set(old.namelist())): z.writestr(zipfile.ZipInfo(x, (2027, 1, 2, 0, 0, 0)), own[x].read_bytes(), zipfile.ZIP_DEFLATED); k += 1
assert {x for x in own if "/menu/" not in x} <= set(old.namelist()); print(f"{k} kept, {g} left out; {was/1e6:.0f} -> {sz/1e6:.0f} MB; zip {(R/'release/out/PPSA99224-0.4.0.zip').stat().st_size/1e6:.0f} -> {out.stat().st_size/1e6:.0f} MB")
# The unpacked copy is what goes to the PS5: bring it level with the zip every time (2027-01-01: a stale loader in it spoiled a test).
import zipfile as _z, pathlib as _p
_u = _p.Path(__file__).resolve().parent.parent / "standalone/lean"; _a = _z.ZipFile(_p.Path(__file__).resolve().parent / "out/PPSA99224-lean.zip"); _w = []; _k = set()
for _i in _a.infolist():
    if _i.is_dir(): continue
    _f = _u / _i.filename[_i.filename.index("PPSA99224/"):]; _k.add(_f); _b = _a.read(_i)
    if not _f.exists() or _f.read_bytes() != _b: _f.parent.mkdir(parents=True, exist_ok=True); _f.write_bytes(_b); _w.append(_f.name)
print("unpacked copy level with the zip; updated:", _w, "not in the zip:", [str(x.relative_to(_u)) for x in (_u / "PPSA99224").rglob("*") if x.is_file() and x not in _k][:5])
