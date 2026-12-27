#!/usr/bin/env python3
"""Take libraries a 32-bit ELF program lists but does not use out of its list.

    elf_drop_needed.py IN OUT LIBRARY...

Only the dynamic section changes, the code stays as it is. For prebuilt
programs without their source. Check first that no symbol comes from them:
readelf -W --dyn-syms IN, readelf -WV IN.
"""
import struct,sys
b=bytearray(open(sys.argv[1],'rb').read()); drop=set(x.encode() for x in sys.argv[3:])
assert b[:6]==b'\x7fELF\x01\x01'
ph,=struct.unpack_from('<I',b,28); n,=struct.unpack_from('<H',b,44); segs=[struct.unpack_from('<8I',b,ph+32*i) for i in range(n)]
def off(v): return next(v-s[2]+s[1] for s in segs if s[0]==1 and s[2]<=v<s[2]+s[4])
d=next(s for s in segs if s[0]==2); e=[struct.unpack_from('<2I',b,d[1]+8*i) for i in range(d[4]//8)]
st=off(next(v for t,v in e if t==5))
keep=[(t,v) for t,v in e if not(t==1 and bytes(b[st+v:b.index(0,st+v)]) in drop)]
assert len(e)-len(keep)==len(drop); keep+=[(0,0)]*(len(e)-len(keep))
for i,x in enumerate(keep): struct.pack_into('<2I',b,d[1]+8*i,*x)
open(sys.argv[2],'wb').write(b)
