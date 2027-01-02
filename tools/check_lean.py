#!/usr/bin/env python3
"""Every file of the small app against the release: what changed, and that a Windows file without debug data still loads as the same bytes at the same places."""
import zipfile,struct,pathlib
R=pathlib.Path(__file__).resolve().parents[1]; o=zipfile.ZipFile(R/'release/out/PPSA99224-0.4.0.zip'); n=zipfile.ZipFile(R/'setup/out/PPSA99224-lean.zip'); assert n.testzip() is None
def image(b):
    e=struct.unpack_from('<I',b,60)[0]; k=struct.unpack_from('<H',b,e+6)[0]; T=e+24+struct.unpack_from('<H',b,e+20)[0]; h=bytearray(b[:T]); h[e+12:e+20]=bytes(8); m=[]
    for s in range(k):
        vs,va,rs,rp=struct.unpack_from('<IIII',b,T+40*s+8); assert not rs or rp+rs<=len(b); m.append((va,vs,b[T+40*s+24:T+40*s+40],b[rp:rp+rs] if rs else b''))
    return bytes(h),m
ch=[]; cut=c=0
new=sorted(set(n.namelist())-set(o.namelist())); print('new files:',new); assert all(x.startswith('PPSA99224/pc5/reskate/menu/') for x in new)
for i in n.infolist():
    if i.filename in new: continue
    a,b=o.read(i.filename),n.read(i.filename)
    if a==b: continue
    if '/x86_64-windows/' not in i.filename: ch.append(i.filename[10:]); continue
    (ha,ma),(hb,mb)=image(a),image(b); assert ha==hb and len(ma)==len(mb),i.filename; seen=False
    for x,y in zip(ma,mb):
        assert x[:3]==y[:3],i.filename
        if y[3]!=x[3]: assert y[3]==b'' and struct.unpack('<I',x[2][12:16])[0]&0x02000000,(i.filename,x[2]); seen=True   # emptied: marked "can be discarded"
        else: assert not seen
    c+=1; cut+=len(a)-len(b)
print(f'{c} Windows files without debug data ({cut/1e6:.1f} MB), all else of them the same; other changed files: {sorted(ch)}')
