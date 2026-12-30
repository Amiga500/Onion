# parts.py with the light of the "Realistic" set: icons.py draws with these too
import importlib.util
import os
import real_parts as st
_s = importlib.util.spec_from_file_location("parts0", os.path.join(os.path.dirname(os.path.abspath(__file__)), "parts.py"))
_m = importlib.util.module_from_spec(_s)
_s.loader.exec_module(_m)
globals().update({k: v for k, v in vars(_m).items() if not k.startswith("__")})
def _c(c): return c if isinstance(c,str) else c[1]
def body(p,c,ex=(6,12),rim=18):
    s=st.B(p,_c(c)); k=min(1,rim/18); return s if k>.95 else s.replace('stroke-width="13"','stroke-width="%g"'%(13*k)).replace('stroke-width="5"','stroke-width="%g"'%max(3,5*k))
def panel(p,c='#26272b',o=1):
    if c.startswith('url'): return _m.panel(p,c,o)
    c={'#000':'#1d1e21'}.get(c,c); s=st.P(p,c); return s if o==1 else '<g opacity="%g">%s</g>'%(o,s)
def screen(x,y,w,h,c=('','#4f8fd6',''),r=6): return st.S(x,y,w,h,c[1],min(r,10))
def dpad(cx,cy,s,a,c=BK,sh=1): return st.D(cx,cy,s,a,_c(c))
def btn(cx,cy,r,c=BK): return st.O(cx,cy,r,_c(c))
def pill(cx,cy,l,w,rot=0,c=BK): return st.L(cx,cy,l,w*.92,rot,_c(c))
REDB=('#e8665c','#c4242a','#8f1417'); BLUB=('#7f98ff','#3159b8','#17237c'); GRNB=('#5fd8a8','#2b8f56','#0b5a3c'); YELB=('#ffe98a','#e3b022','#b98605'); PURB=('#c98be8','#7d4a9c','#54206f'); MAGB=('#f07ab0','#a3195b','#6c1036')
LIGHT=('#f1f1ee','#cbc9c4','#9b9b97','#5f5f5c'); DARK=('#6a6d75','#393a40','#25262b','#0d0e10')
def svg(s,vb):
    b=_m.svg('',vb); i=b.index('</defs>'); return b[:i]+''.join(st.DEF)+st.DEFS+b[i:b.index('</svg>')]+s+'</svg>'
