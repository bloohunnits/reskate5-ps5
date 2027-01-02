#!/usr/bin/env python3
"""symbols.py <folder>: how many bytes of each Windows file are debug data only (symbol table, strings, .debug sections)."""
import sys,struct,pathlib
def plan(b):
    """(end of what is kept, header edits) or None when there is nothing to take out or the file isn't the plain shape."""
    if b[:2]!=b"MZ": return None
    e=struct.unpack_from("<I",b,60)[0]
    if b[e:e+4]!=b"PE\0\0": return None
    n,_,sp,sn,oh=struct.unpack_from("<HIIIH",b,e+6)
    if not sp or sp+18*sn+4>len(b): return None
    st=sp+18*sn; sl=struct.unpack_from("<I",b,st)[0]; end=st+sl; T=e+24+oh; S=[]
    for i in range(n):
        nm,vs,va,rs,rp=struct.unpack_from("<8sIIII",b,T+40*i); nm=nm.rstrip(b"\0")
        if nm[:1]==b"/": z=st+int(nm[1:]); nm=b[z:b.index(b"\0",z)]
        S.append((nm,va,vs,rp,rs,T+40*i))
    k=len(S)
    while k and S[k-1][0].startswith(b".debug"): k-=1
    if any(s[0].startswith(b".debug") or (len(s[0])>8 and s[0]!=b".eh_frame") for s in S[:k]) or any(b[end:].strip(b"\0")): return None
    keep=max([s[3]+s[4] for s in S[:k] if s[4]]+[T+40*n])
    if any(s[3]<keep for s in S[k:] if s[4]) or sp<keep: return None
    return keep,e,T,k,n,S
if __name__=="__main__":
    t=g=c=bad=0
    for f in pathlib.Path(sys.argv[1]).rglob("*"):
        if f.suffix.lower() in (".dll",".exe",".sys",".drv",".ocx",".cpl",".acm",".ax",".tlb",".ds"):
            b=f.read_bytes(); t+=len(b); p=plan(b)
            if p: g+=len(b)-p[0]; c+=1
            elif b[:2]==b"MZ" and struct.unpack_from("<I",b,struct.unpack_from("<I",b,60)[0]+12)[0]: bad+=1
    print(f"{t/1e6:.0f} MB of Windows files, {g/1e6:.1f} MB debug data in {c}, {bad} with symbols left alone")
