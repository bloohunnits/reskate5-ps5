#!/usr/bin/env python3
"""slim.py: the part of the small app that is proven unused, for make_lean.py. Libraries a mod could load, languages, fonts and .NET's files stay."""
import struct,pathlib,sys
sys.path.insert(0,str(pathlib.Path(__file__).parent)); import symbols
WIN="win/wine/lib/wine/x86_64-windows/"
def drop(n): return n=="pc5child.elf" or n.startswith("pc5/ui/")   # PC5's program starter (always off) and its menus' pictures
def strip(b):
    """The same file with its .debug sections empty and no symbol table. Every section keeps its place and size in memory (a .debug one reads as zeros there,
    nothing that runs reads it), so addresses, imports and the image's size stay the same. Files without .debug sections have nothing worth taking."""
    p=symbols.plan(b)
    if not p or p[3]==p[4]: return b
    keep,e,T,k,n,S=p; o=bytearray(b[:keep]); struct.pack_into("<II",o,e+12,0,0)
    for i in range(n):
        q=T+40*i
        if b[q:q+1]==b"/": o[q:q+8]=S[i][0][:8].ljust(8,b"\0")   # a long name has no string table any more
        if i>=k: struct.pack_into("<II",o,q+16,0,0)
    return bytes(o)
