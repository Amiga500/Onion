# The "Realistic" set: true shapes and colours, thin edges, soft light
def rr(x,y,w,h,r,R=None,tr=None,bl=None):
    a=r; b=r if tr is None else tr; c=r if R is None else R; d=r if bl is None else bl
    return 'M%g %gH%gA%g %g 0 0 1 %g %gV%gA%g %g 0 0 1 %g %gH%gA%g %g 0 0 1 %g %gV%gA%g %g 0 0 1 %g %gZ'%(x+a,y,x+w-b,b,b,x+w,y+b,y+h-c,c,c,x+w-c,y+h,x+d,d,d,x,y+h-d,y+a,a,a,x+a,y)
DEF=[]; n=[0]
def uid(): n[0]+=1; return 'u%d'%n[0]
def mix(c,t,k): 
    a=[int(c[i:i+2],16) for i in (1,3,5)]; b=[int(t[i:i+2],16) for i in (1,3,5)]; return '#%02x%02x%02x'%tuple(round(x+(y-x)*k) for x,y in zip(a,b))
li=lambda c,k: mix(c,'#ffffff',k)
dk=lambda c,k: mix(c,'#000000',k)
def lin(a,b,c=None,x2=0,y2=1):
    i=uid(); DEF.append('<linearGradient id="%s" x1="0" y1="0" x2="%g" y2="%g"><stop offset="0" stop-color="%s"/>%s<stop offset="1" stop-color="%s"/></linearGradient>'%(i,x2,y2,a,'<stop offset=".5" stop-color="%s"/>'%b if c else '',c or b)); return 'url(#%s)'%i
def B(p,c):  # a body
    # black bodies: a thin light edge, for dark themes
    e='' if sum(int(c[k:k+2],16) for k in (1,3,5))>240 else '<path d="%s" fill="none" stroke="#b4bac6" stroke-width="15" stroke-linejoin="round" opacity=".75"/>'%p
    i=uid(); return e+'<g filter="url(#drop)"><path d="%s" fill="%s" stroke="%s" stroke-width="5"/></g><clipPath id="%s"><path d="%s"/></clipPath><g clip-path="url(#%s)"><path d="%s" fill="none" stroke="#fff" stroke-opacity=".55" stroke-width="13" filter="url(#soft)" transform="translate(3 6)"/><path d="%s" fill="none" stroke="#000" stroke-opacity=".35" stroke-width="13" filter="url(#soft)" transform="translate(-3 -7)"/></g>'%(p,lin(li(c,.16),c,dk(c,.16)),dk(c,.62),i,p,i,p,p)
def P(p,c,o=1): # a part set into the body
    return '<path d="%s" fill="%s" stroke="#000" stroke-opacity=".45" stroke-width="4"/><path d="%s" fill="none" stroke="#fff" stroke-opacity=".3" stroke-width="3" transform="translate(1 4)"/>'%(p,lin(dk(c,.14),li(c,.05)),p)
def S(x,y,w,h,c='#8a9a3a',r=6):
    p=rr(x,y,w,h,r)
    return '<path d="%s" fill="%s" stroke="#0a0b0d" stroke-width="6"/><path d="M%g %gH%gL%g %gH%gZ" fill="#fff" opacity=".13"/>'%(p,lin(li(c,.1),dk(c,.22)),x+3,y+3,x+w*.62,x+w*.3,y+h-3,x+3)
def D(cx,cy,s,a,c='#2b2c30'):
    p='M%g %gH%gV%gH%gV%gH%gV%gH%gV%gH%gV%gH%gZ'%(cx-a,cy-s,cx+a,cy-a,cx+s,cy+a,cx+a,cy+s,cx-a,cy+a,cx-s,cy-a,cx-a)
    return '<g filter="url(#sm)"><path d="%s" fill="%s" stroke="#0b0b0d" stroke-width="7" stroke-linejoin="round"/></g><path d="%s" fill="none" stroke="#fff" stroke-opacity=".28" stroke-width="3" transform="translate(%g %g) scale(.9)"/><circle cx="%g" cy="%g" r="%g" fill="#000" opacity=".35"/>'%(p,lin(li(c,.2),dk(c,.12)),p,cx*.1,cy*.1,cx,cy,a*.55)
def O(cx,cy,r,c='#2b2c30'):
    return '<circle cx="%g" cy="%g" r="%g" fill="%s" stroke="#0b0b0d" stroke-width="4" filter="url(#sm)"/><ellipse cx="%g" cy="%g" rx="%g" ry="%g" fill="#fff" opacity=".28"/>'%(cx,cy,r,lin(li(c,.22),dk(c,.2)),cx,cy-r*.42,r*.6,r*.32)
def L(cx,cy,l,w,rot=0,c='#2b2c30'):
    s='M%g %gH%g'%(cx-l/2+w/2,cy,cx+l/2-w/2); t='transform="rotate(%g %g %g)"'%(rot,cx,cy)
    return '<g filter="url(#sm)"><path d="%s" %s stroke="#0b0b0d" stroke-width="%g" stroke-linecap="round"/></g><path d="%s" %s stroke="%s" stroke-width="%g" stroke-linecap="round"/>'%(s,t,w+4,s,t,li(c,.08),w-3)
def R(cx,cy,r,c,w=5): # a ring drawn on the body
    return '<circle cx="%g" cy="%g" r="%g" fill="none" stroke="%s" stroke-width="%g"/>'%(cx,cy,r,c,w)
def T(d,c,w): return '<path d="%s" fill="none" stroke="%s" stroke-width="%g" stroke-linecap="round" stroke-linejoin="round"/>'%(d,c,w)
DEFS='<filter id="soft"><feGaussianBlur stdDeviation="5"/></filter><filter id="drop" x="-20%" y="-20%" width="150%" height="150%"><feDropShadow dx="0" dy="9" stdDeviation="9" flood-color="#000" flood-opacity=".6"/></filter><filter id="sm" x="-40%" y="-40%" width="190%" height="190%"><feDropShadow dx="0" dy="4" stdDeviation="3" flood-color="#000" flood-opacity=".5"/></filter>'
def faithful():
    I={}
    GR='#c9c7c1'; BKK='#2b2c30'; MG='#a3195b'
    I['gb']=B(rr(0,0,370,612,20,96),GR)+T('M0 34H370M34 0V34M336 0V34','#8f8d88',5)+P(rr(32,58,306,234,16,56),'#6c6d78')+S(84,86,202,178,'#8c9a28')+O(56,164,9,'#e0342b')+T('M48 74H150M220 74H322','#b0285e',5)+D(90,394,56,19)+O(310,372,28,MG)+O(238,404,28,MG)+L(140,508,54,17,-26,'#77777c')+L(212,508,54,17,-26,'#77777c')+''.join(T('M%g 566L%g 510'%(250+i*19-20,250+i*19+8),'#8f8d88',8) for i in range(5))
    IN='#4d43a8'
    I['gba']=B('M96 6H170Q180 0 200 0H400Q420 0 430 6H504Q540 8 552 44L600 130Q606 240 566 276Q440 344 300 344Q160 344 34 276Q-6 240 0 130L48 44Q60 8 96 6Z',IN)+T('M58 40Q90 24 160 26M542 40Q510 24 440 26','#8a82d4',8)+P('M168 34H432Q448 34 448 50V240Q440 292 300 296Q160 292 152 240V50Q152 34 168 34Z','#17171b')+S(184,58,232,156,'#7d8a86')+D(80,142,46,16,'#b9bac2')+O(542,134,25,'#b9bac2')+O(482,160,25,'#b9bac2')+O(112,218,9,'#b9bac2')+O(112,248,9,'#b9bac2')+''.join(T('M%g %gL%g %g'%(474+i*4,222+i*13,530+i*2,208+i*13),'#2c2570',6) for i in range(4))+O(478,74,8,'#4fe06a')
    LV='#8f8a9c'
    I['sfc']=B('M96 20Q100 -4 150 -6H210V30H96ZM504 20Q500 -4 450 -6H390V30H504Z','#aaa9a6')+B('M140 6H460A137 137 0 0 1 460 280Q408 280 374 246H226Q192 280 140 280A137 137 0 0 1 140 6Z','#cfcdc8')+R(134,143,78,'#a5a39e')+D(134,143,54,18)+P('M466 28A114 114 0 1 1 465.9 28Z',LV)+T('M412 144L466 90M466 196L520 142','#d9d7d2',74)+O(466,88,27,'#2f62c4')+O(412,143,27,'#2f9e4c')+O(520,143,27,'#cf2b2c')+O(466,198,27,'#e8b51f')+L(262,166,52,17,-45,'#6c6d78')+L(322,166,52,17,-45,'#6c6d78')
    PG='#bcbcbe'
    I['ps']=B(rr(70,-14,92,50,22)+rr(438,-14,92,50,22),'#a5a5a8')+B('M112 14Q160 10 186 50H414Q440 10 488 14Q566 20 582 100L600 330Q606 410 548 414Q506 414 484 360L432 236Q420 218 396 218H204Q180 218 168 236L116 360Q94 414 52 414Q-6 410 0 330L18 100Q34 20 112 14Z',PG)+R(108,124,88,'#98989b')+R(492,124,88,'#98989b')+P(rr(88,58,40,48,10)+rr(88,142,40,48,10)+rr(42,104,48,40,10)+rr(126,104,48,40,10),'#3a3b40')+O(492,70,27,'#2b8f56')+O(546,124,27,'#c4242a')+O(492,178,27,'#3159b8')+O(438,124,27,'#a3195b')+P(rr(240,146,40,24,6),'#3a3b40')+P('M322 144L360 158L322 172Z','#3a3b40')
    I['md']=B('M300 0C480 0 600 80 600 220C600 330 520 372 470 316C440 272 390 254 300 254C210 254 160 272 130 316C80 372 0 330 0 220C0 80 120 0 300 0Z','#35363b')+P('M136 66A92 92 0 1 1 135.9 66Z','#1d1e21')+R(136,158,64,'#55575e',6)+D(136,158,54,18,'#46484f')+T('M136 74V84M136 232V242M52 158H62M210 158H220','#e0342b',9)+P('M392 226Q360 190 400 162L500 96Q556 74 566 124Q568 160 536 178L436 236Q410 246 392 226Z','#1d1e21')+O(424,198,29,'#4a4c53')+O(478,158,29,'#4a4c53')+O(532,122,29,'#4a4c53')+L(420,86,74,28,-30,'#8d9096')
    I['fc']=B(rr(0,0,600,262,12),'#d3d1cb')+P(rr(20,44,560,196,10),'#26272b')+D(100,150,66,22,'#33343a')+''.join(P(rr(200,y,150,h,6),'#8b8b8f') for y,h in ((44,18),(76,24),(114,26)))+P(rr(200,154,150,50,8),'#c4c2bc')+P(rr(200,218,150,22,6),'#8b8b8f')+L(240,180,46,20)+L(310,180,46,20)+P(rr(392,136,76,76,8)+rr(484,136,76,76,8),'#c4c2bc')+O(430,174,31,'#cc1f26')+O(522,174,31,'#cc1f26')+T('M396 110H466M488 110H558','#cc1f26',7)
    WH='#dfe1e6'
    I['nds']=B(rr(0,0,560,290,26,14,26,14),WH)+B(rr(0,310,560,290,14,26,14,26),WH)+P(rr(40,284,480,34,10),'#a9acb5')+S(136,34,288,216,'#3f86d8')+S(136,344,288,216,'#3f86d8')+D(66,430,40,14,'#a9acb5')+O(494,392,17,'#a9acb5')+O(526,426,17,'#a9acb5')+O(494,460,17,'#a9acb5')+O(462,426,17,'#a9acb5')+''.join(O(x,y,5,'#77777c') for x in (56,78,482,504) for y in (130,150))+O(478,516,9,'#a9acb5')+O(478,546,9,'#a9acb5')
    BE='#c9b999'; BR='#4b3a2c'
    k=''
    for j in range(4):
        for i in range(14): k+=P(rr(42+(j%2)*9+i*30.5,118+j*34,26,28,5),BR)
    I['c64']=B('M24 0H576Q596 0 598 20L612 300Q612 330 584 330H16Q-12 330 -12 300L2 20Q4 0 24 0Z',BE)+T('M-4 86H604','#9b8a68',6)+P(rr(34,26,120,34,5),'#e6ddc8')+''.join(T('M%g 43h14'%(48+i*17),c,16) for i,c in enumerate(('#d22a2c','#e8791a','#f2bd1f','#2f9e4c','#2f62c4')))+''.join(T('M%g 22V64'%(420+i*17),'#9b8a68',6) for i in range(10))+k+P(rr(120,254,290,28,6),BR)+''.join(P(rr(510,118+j*42,52,34,5),'#8f7d62') for j in range(4))
    I['arcade']=cabinet('#a8242c')
    return I

def cabinet(RD,scr='#3f86d8',mark='',top='#e8b51f'):
    return B('M84 30L0 74V136L36 168L30 330L0 366V600L96 650L96 30Z',dk(RD,.35))+B('M84 30L372 0L384 84L340 128L368 318L400 366V620L96 650V392L70 356L88 150L72 110Z',RD)+P('M98 48L360 20L368 76L98 108Z',top)+P('M112 130L326 106L350 300L108 330Z','#17171b')+'<g transform="translate(0 28) skewY(-6)">'+S(134,142,186,140,scr)+mark+'</g>'+P('M88 352L362 322L390 368L96 400Z','#33343a')+T('M170 372V326','#c9cbd0',10)+O(170,318,23,'#cf2b2c')+O(246,362,14,'#e8b51f')+O(292,356,14,'#2f9e4c')+O(338,350,14,'#2f62c4')+P('M160 448L336 432V566L160 584Z','#26272b')+T('M206 480V506M284 473V499','#e8b51f',10)
