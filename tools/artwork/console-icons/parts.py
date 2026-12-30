# lib.py : the parts of the console icons (bodies, screens, buttons), one style; every icon is an SVG made from them
G={}; N=[0]
def nid(): N[0]+=1; return 'i%d'%N[0]
def grad(a,b,c,*_):
    k=(a,b,c)
    if k not in G: G[k]='g%d'%len(G)
    return 'url(#%s)'%G[k]
LIGHT=('#f1f1ee','#cfcfcb','#9b9b97','#5f5f5c'); DARK=('#6a6d75','#3f4148','#25262b','#0d0e10'); GREY=('#b9bbc0','#8d9096','#63666d','#37393e')
BLUE=('#7fa0ff','#4b62d6','#2f3b9c','#1a2160'); RED=('#ff6a5c','#cf2b2c','#8f1518','#4d0a0c'); TEAL=('#62d2e4','#1f9bb9','#147f94','#0e5a6c'); CREAM=('#f3ead2','#d9ccaa','#a99a74','#65593d')
BK=('#5a5b61','#38393e','#232428')
def rr(x,y,w,h,r,R=None,tr=None,bl=None):
    a=r; b=r if tr is None else tr; c=r if R is None else R; d=r if bl is None else bl
    return 'M%g %gH%gA%g %g 0 0 1 %g %gV%gA%g %g 0 0 1 %g %gH%gA%g %g 0 0 1 %g %gV%gA%g %g 0 0 1 %g %gZ'%(x+a,y,x+w-b,b,b,x+w,y+b,y+h-c,c,c,x+w-c,y+h,x+d,d,d,x,y+h-d,y+a,a,a,x+a,y)
# Black consoles on a dark theme: a thin light edge outside the body
def edge(p,c,ex):
    if sum(int(c[1][i:i+2],16) for i in (1,3,5))>240: return ''
    return '<g fill="#b4bac6" stroke="#b4bac6" stroke-width="13" stroke-linejoin="round" opacity=".8"><path d="%s"/><path d="%s" transform="translate(%g %g)"/></g>'%(p,p,ex[0],ex[1])
def body(p,c,ex=(6,12),rim=18):
    i=nid(); return edge(p,c,ex)+'<path d="%s" fill="%s" transform="translate(%g %g)"/><path d="%s" fill="%s"/><clipPath id="%s"><path d="%s"/></clipPath><path d="%s" fill="none" stroke="url(#rim)" stroke-width="%g" clip-path="url(#%s)"/>'%(p,c[3],ex[0],ex[1],p,grad(*c[:3]),i,p,p,rim,i)
def panel(p,c='#26272b',o=1): return '<path d="%s" fill="%s" opacity="%g"/><path d="%s" fill="none" stroke="#000" stroke-opacity=".45" stroke-width="5"/><path d="%s" fill="none" stroke="#fff" stroke-opacity=".28" stroke-width="4" transform="translate(3 4)" opacity=".5"/>'%(p,c,o,p,p)
def screen(x,y,w,h,c=('#8fd0ff','#2f7df0','#123a9c'),r=10):
    i=nid(); return '<rect x="%g" y="%g" width="%g" height="%g" rx="%g" fill="%s" stroke="#08090b" stroke-width="8"/><clipPath id="%s"><rect x="%g" y="%g" width="%g" height="%g" rx="%g"/></clipPath><path d="M%g %gH%gL%g %gH%gZ" fill="#fff" opacity=".24" clip-path="url(#%s)"/>'%(x,y,w,h,r,grad(*c),i,x+4,y+4,w-8,h-8,r-3,x,y,x+w*.72,x+w*.34,y+h,x,i)
def dpad(cx,cy,s,a,c=BK,sh=1):
    p='M%g %gH%gV%gH%gV%gH%gV%gH%gV%gH%gV%gH%gZ'%(cx-a,cy-s,cx+a,cy-a,cx+s,cy+a,cx+a,cy+s,cx-a,cy+a,cx-s,cy-a,cx-a)
    return '<g filter="url(#sh)"><path d="%s" fill="%s" stroke="#0d0d0f" stroke-width="11" stroke-linejoin="round"/></g><path d="%s" fill="none" stroke="#fff" stroke-opacity=".25" stroke-width="4" stroke-linejoin="round" transform="translate(%g %g) scale(.88)"/><circle cx="%g" cy="%g" r="%g" fill="#1b1c1f"/>'%(p,grad(*c),p,cx*.12,cy*.12,cx,cy,a*.5)
def btn(cx,cy,r,c=BK):
    if isinstance(c,str): c=(c,c,c)
    return '<circle cx="%g" cy="%g" r="%g" fill="%s" stroke="#0d0d0f" stroke-width="7" filter="url(#sh)"/><circle cx="%g" cy="%g" r="%g" fill="none" stroke="#fff" stroke-opacity=".3" stroke-width="4"/><ellipse cx="%g" cy="%g" rx="%g" ry="%g" fill="#fff" opacity=".42" transform="rotate(-32 %g %g)"/>'%(cx,cy,r,grad(*c),cx,cy,r-6,cx-r*.28,cy-r*.38,r*.42,r*.22,cx-r*.28,cy-r*.38)
def pill(cx,cy,l,w,rot=0,c=BK): return '<g transform="rotate(%g %g %g)"><rect x="%g" y="%g" width="%g" height="%g" rx="%g" fill="%s" stroke="#0d0d0f" stroke-width="6" filter="url(#sh)"/><rect x="%g" y="%g" width="%g" height="4" rx="2" fill="#fff" opacity=".4"/></g>'%(rot,cx,cy,cx-l/2,cy-w/2,l,w,w/2,grad(*c),cx-l/2+w*.4,cy-w/2+6,l-w*.8)
def slots(x,y,n,dx,dy,l,rot,c='#1a1a1c',w=9): return ''.join('<rect x="%g" y="%g" width="%g" height="%g" rx="%g" fill="%s" opacity=".75" transform="rotate(%g %g %g)"/>'%(x+i*dx-l/2,y+i*dy-w/2,l,w,w/2,c,rot,x+i*dx,y+i*dy) for i in range(n))
def dots(x,y,nx,ny,d,r,c='#1a1a1c'): return ''.join('<circle cx="%g" cy="%g" r="%g" fill="%s" opacity=".8"/>'%(x+i*d,y+j*d,r,c) for i in range(nx) for j in range(ny))
REDB=('#ff7a6e','#d22a2c','#8f1417'); BLUB=('#7f98ff','#2c45c4','#17237c'); GRNB=('#5fd8a8','#159463','#0b5a3c'); YELB=('#ffe98a','#f2bd1f','#b98605'); PURB=('#c98be8','#8a3fb4','#54206f'); MAGB=('#f07ab0','#b3265f','#6c1036'); GRYB=('#d9dadd','#a4a6ab','#6d7076'); LAVB=('#cfc4f5','#9b8bd6','#6657a0')
def svg(s,vb):
    g=''.join('<linearGradient id="%s" x1="0" y1="0" x2=".7" y2="1"><stop offset="0" stop-color="%s"/><stop offset=".5" stop-color="%s"/><stop offset="1" stop-color="%s"/></linearGradient>'%((v,)+k) for k,v in G.items())
    return '<svg xmlns="http://www.w3.org/2000/svg" viewBox="%s"><defs>%s<linearGradient id="rim" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="#fff" stop-opacity=".95"/><stop offset=".4" stop-color="#fff" stop-opacity=".3"/><stop offset=".7" stop-color="#000" stop-opacity=".14"/><stop offset="1" stop-color="#000" stop-opacity=".42"/></linearGradient><filter id="sh" x="-40%%" y="-40%%" width="190%%" height="190%%"><feDropShadow dx="4" dy="7" stdDeviation="4" flood-color="#000" flood-opacity=".45"/></filter></defs>%s</svg>'%(vb,g,s)
