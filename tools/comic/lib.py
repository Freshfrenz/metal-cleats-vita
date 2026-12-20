import math, random
W,H=1760,928
INK='#14161c'
RED='#d8222b'
def head(svg_id='h'): pass
DEFS=f'''<defs>
 <linearGradient id="gold" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#fff1a0"/><stop offset="0.45" stop-color="#f5c22e"/><stop offset="1" stop-color="#c98a12"/></linearGradient>
 <linearGradient id="sky" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#ffd9a8"/><stop offset="1" stop-color="#fff3df"/></linearGradient>
 <linearGradient id="skyblue" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#8fd0ff"/><stop offset="1" stop-color="#e6f6ff"/></linearGradient>
 <linearGradient id="room" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#5b7bd6"/><stop offset="1" stop-color="#9fb6f2"/></linearGradient>
 <pattern id="tone" width="14" height="14" patternUnits="userSpaceOnUse" patternTransform="rotate(30)"><circle cx="7" cy="7" r="2.6" fill="{INK}" opacity="0.28"/></pattern>
 <pattern id="tone2" width="10" height="10" patternUnits="userSpaceOnUse" patternTransform="rotate(30)"><circle cx="5" cy="5" r="2.2" fill="{INK}" opacity="0.35"/></pattern>
 <radialGradient id="glow" cx="0.5" cy="0.5" r="0.5"><stop offset="0" stop-color="#fff7c0" stop-opacity="0.95"/><stop offset="1" stop-color="#fff7c0" stop-opacity="0"/></radialGradient>
 <clipPath id="frame"><rect x="14" y="14" width="{W-28}" height="{H-28}"/></clipPath>
</defs>'''
def page(body,bg='#fffdf6'):
    return f'''<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}">{DEFS}
<rect width="{W}" height="{H}" fill="{bg}"/><g clip-path="url(#frame)">{body}</g>
<rect x="14" y="14" width="{W-28}" height="{H-28}" fill="none" stroke="{INK}" stroke-width="12"/></svg>'''
def lines(cx,cy,n=90,r0=260,r1=1500,col=INK,op=0.55,seed=1):
    random.seed(seed); s=''
    for i in range(n):
        a=i/n*2*math.pi+random.uniform(-0.02,0.02); w=random.uniform(0.004,0.014); r=r0+random.uniform(-40,60)
        p=[(cx+math.cos(a-w)*r1,cy+math.sin(a-w)*r1),(cx+math.cos(a)*r,cy+math.sin(a)*r),(cx+math.cos(a+w)*r1,cy+math.sin(a+w)*r1)]
        s+=f'<path d="M{p[0][0]:.0f},{p[0][1]:.0f} L{p[1][0]:.0f},{p[1][1]:.0f} L{p[2][0]:.0f},{p[2][1]:.0f}Z" fill="{col}" opacity="{op}"/>'
    return s
def sparkle(x,y,s,col='#fff'):
    return f'<path d="M{x},{y-s} Q{x+s*0.15},{y-s*0.15} {x+s},{y} Q{x+s*0.15},{y+s*0.15} {x},{y+s} Q{x-s*0.15},{y+s*0.15} {x-s},{y} Q{x-s*0.15},{y-s*0.15} {x},{y-s}Z" fill="{col}" stroke="{INK}" stroke-width="3"/>'
def caption(x,y,w,title,l1,l2=''):
    h=150 if l2 else 112
    s=f'<rect x="{x}" y="{y}" width="{w}" height="{h}" fill="#fff8d6" stroke="{INK}" stroke-width="6"/>'
    s+=f'<text x="{x+24}" y="{y+48}" font-family="Bangers" font-size="34" fill="{RED}" letter-spacing="2">{title}</text>'
    s+=f'<text x="{x+24}" y="{y+92}" font-family="Comic Neue" font-weight="bold" font-size="36" fill="{INK}">{l1}</text>'
    if l2: s+=f'<text x="{x+24}" y="{y+132}" font-family="Comic Neue" font-weight="bold" font-size="36" fill="{INK}">{l2}</text>'
    return s
def bubble(x,y,w,h,tx,ty,text_lines,size=44,shout=False):
    # speech bubble with a tail pointing at (tx,ty)
    cx=x+w/2
    s=''
    if shout:
        pts=[]; n=26
        for i in range(n):
            a=i/n*2*math.pi; r=1.0 if i%2==0 else 0.86
            pts.append((cx+math.cos(a)*w/2*r*1.08, y+h/2+math.sin(a)*h/2*r*1.12))
        s+=f'<path d="M{tx},{ty} L{cx-40},{y+h/2} L{cx+30},{y+h/2}Z" fill="#fff" stroke="{INK}" stroke-width="6" stroke-linejoin="round"/>'
        s+='<path d="'+'M'+' L'.join(f'{p[0]:.0f},{p[1]:.0f}' for p in pts)+'Z" fill="#fff" stroke="'+INK+'" stroke-width="7" stroke-linejoin="round"/>'
    else:
        bx=max(x+60,min(x+w-60,tx))
        s+=f'<path d="M{bx-34},{y+h-10} L{tx},{ty} L{bx+24},{y+h-10}Z" fill="#fff" stroke="{INK}" stroke-width="6" stroke-linejoin="round"/>'
        s+=f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="{min(h/2,70)}" fill="#fff" stroke="{INK}" stroke-width="6"/>'
        s+=f'<path d="M{bx-28},{y+h-6} L{bx+18},{y+h-6}" stroke="#fff" stroke-width="10"/>'
    n=len(text_lines); lh=size*1.15
    for i,t in enumerate(text_lines):
        yy=y+h/2-(n-1)*lh/2+i*lh+size*0.35
        fam='Bangers' if shout else 'Comic Neue'
        s+=f'<text x="{cx}" y="{yy:.0f}" font-family="{fam}" font-weight="bold" font-size="{size}" text-anchor="middle" fill="{INK}" letter-spacing="{2 if shout else 0}">{t}</text>'
    return s
def sfx(x,y,text,size=110,rot=-6,col='#f5c22e'):
    return f'<text x="{x}" y="{y}" font-family="Bangers" font-size="{size}" text-anchor="middle" fill="{col}" stroke="{INK}" stroke-width="7" paint-order="stroke" transform="rotate({rot} {x} {y})" letter-spacing="6">{text}</text>'
def boot(x,y,sc,flip=False,rot=0):
    t=f'translate({x},{y}) rotate({rot}) scale({-sc if flip else sc},{sc})'
    return f'''<g transform="{t}">
    <path d="M0,0 L0,-95 Q2,-130 40,-138 L95,-140 Q120,-118 150,-104 Q215,-84 262,-58 Q300,-38 300,-12 Q298,0 280,0 Z" fill="url(#gold)" stroke="{INK}" stroke-width="6" stroke-linejoin="round"/>
    <path d="M40,-138 Q60,-170 98,-168 L110,-142" fill="url(#gold)" stroke="{INK}" stroke-width="6" stroke-linejoin="round"/>
    <path d="M110,-118 L178,-96 M118,-104 L190,-82 M126,-90 L200,-70" stroke="{INK}" stroke-width="5" stroke-linecap="round"/>
    <path d="M150,-102 L160,-110 M165,-97 L176,-104 M180,-91 L192,-98" stroke="#fff" stroke-width="5" stroke-linecap="round"/>
    <path d="M58,-70 L95,-112 L118,-112 L80,-70Z M96,-70 L133,-112 L156,-112 L118,-70Z" fill="{RED}" stroke="{INK}" stroke-width="4"/>
    <path d="M-2,-6 L300,-6" stroke="{INK}" stroke-width="10"/>
    <path d="M18,0 l8,22 l16,0 l6,-22 M90,0 l6,20 l14,0 l5,-20 M190,0 l6,20 l14,0 l5,-20 M250,0 l5,18 l13,0 l4,-18" fill="#f4f4f4" stroke="{INK}" stroke-width="4" stroke-linejoin="round"/>
    <path d="M14,-100 Q60,-128 96,-126" stroke="#fff6c8" stroke-width="7" fill="none" stroke-linecap="round" opacity="0.9"/>
    <path d="M160,-80 Q220,-62 270,-36" stroke="#fff6c8" stroke-width="6" fill="none" stroke-linecap="round" opacity="0.8"/>
    </g>'''
SKIN='#f4c9a2'
def milan_head(face='surprised',cap=True):
    # head centred around (0,200), looking right; 'face' sets the expression
    s=f'''<path d="M-24,290 L24,290 L22,320 L-22,320Z" fill="#e8b48c" stroke="{INK}" stroke-width="5"/>
  <path d="M-80,200 Q-86,120 -10,108 Q70,104 84,180 Q92,250 60,282 Q20,312 -24,306 Q-74,296 -80,200Z" fill="{SKIN}" stroke="{INK}" stroke-width="6"/>
  <path d="M-80,200 Q-104,196 -100,226 Q-96,250 -74,246" fill="{SKIN}" stroke="{INK}" stroke-width="5"/>
  <path d="M-82,186 Q-92,150 -70,138 L-60,170 L-50,140 L-40,168 Z" fill="#5a3418" stroke="{INK}" stroke-width="4" stroke-linejoin="round"/>
  <path d="M-86,170 Q-90,84 0,74 Q80,70 90,150 L90,164 Q0,150 -86,170Z" fill="{RED}" stroke="{INK}" stroke-width="6" stroke-linejoin="round"/>
  <path d="M60,150 Q150,138 178,160 Q150,178 82,172Z" fill="#b81920" stroke="{INK}" stroke-width="6" stroke-linejoin="round"/>
  <path d="M-30,80 Q-10,110 -8,158" stroke="{INK}" stroke-width="3" fill="none"/>
  <circle cx="0" cy="76" r="8" fill="#b81920" stroke="{INK}" stroke-width="3"/>
  <path d="M-80,120 Q-60,96 -30,88" stroke="#ff7c7c" stroke-width="6" fill="none" stroke-linecap="round"/>
  <path d="M-10,250 L4,246 M-14,262 L0,258" stroke="#e8857a" stroke-width="4" stroke-linecap="round"/>'''
    if face=='surprised':
        s+=f'''<ellipse cx="22" cy="208" rx="17" ry="26" fill="#fff" stroke="{INK}" stroke-width="4"/><ellipse cx="66" cy="206" rx="15" ry="24" fill="#fff" stroke="{INK}" stroke-width="4"/>
  <ellipse cx="28" cy="210" rx="8" ry="12" fill="{INK}"/><ellipse cx="71" cy="208" rx="7" ry="11" fill="{INK}"/><circle cx="31" cy="204" r="3" fill="#fff"/><circle cx="74" cy="202" r="3" fill="#fff"/>
  <path d="M2,172 Q22,160 40,170 M52,170 Q68,160 84,170" stroke="{INK}" stroke-width="5" fill="none" stroke-linecap="round"/>
  <path d="M72,236 Q82,248 74,256" stroke="{INK}" stroke-width="4" fill="none"/>
  <ellipse cx="50" cy="272" rx="12" ry="15" fill="#7a1d1d" stroke="{INK}" stroke-width="4"/>'''
    elif face=='shock':
        s+=f'''<circle cx="24" cy="206" r="26" fill="#fff" stroke="{INK}" stroke-width="5"/><circle cx="70" cy="204" r="23" fill="#fff" stroke="{INK}" stroke-width="5"/>
  <circle cx="26" cy="208" r="5" fill="{INK}"/><circle cx="72" cy="206" r="5" fill="{INK}"/>
  <path d="M0,166 Q20,150 44,164 M52,162 Q70,150 88,164" stroke="{INK}" stroke-width="6" fill="none" stroke-linecap="round"/>
  <path d="M72,236 Q82,248 74,256" stroke="{INK}" stroke-width="4" fill="none"/>
  <path d="M22,262 Q50,250 78,262 Q80,296 50,300 Q20,296 22,262Z" fill="#7a1d1d" stroke="{INK}" stroke-width="5"/>
  <path d="M30,266 L72,266" stroke="#fff" stroke-width="6"/>
  <path d="M-62,214 Q-52,196 -42,214 Q-42,228 -52,228 Q-62,228 -62,214Z" fill="#bfe6ff" stroke="{INK}" stroke-width="3"/>'''
    else: # grin / determined
        s+=f'''<path d="M8,210 Q24,196 40,210" stroke="{INK}" stroke-width="7" fill="none" stroke-linecap="round"/>
  <ellipse cx="66" cy="206" rx="13" ry="18" fill="#fff" stroke="{INK}" stroke-width="4"/><ellipse cx="70" cy="208" rx="7" ry="10" fill="{INK}"/><circle cx="73" cy="203" r="3" fill="#fff"/>
  <path d="M4,176 Q24,182 42,174 M54,176 Q70,166 86,170" stroke="{INK}" stroke-width="6" fill="none" stroke-linecap="round"/>
  <path d="M72,236 Q82,248 74,256" stroke="{INK}" stroke-width="4" fill="none"/>
  <path d="M18,262 Q52,290 84,256 Q60,268 18,262Z" fill="#fff" stroke="{INK}" stroke-width="5" stroke-linejoin="round"/>'''
    return s
def milan(x,y,sc=1,face='surprised',arm='point',bag=True,flip=False):
    t=f'translate({x},{y}) scale({-sc if flip else sc},{sc})'
    s=f'<g transform="{t}"><ellipse cx="0" cy="905" rx="150" ry="20" fill="{INK}" opacity="0.25"/>'
    s+=f'''<path d="M-62,600 L-78,880 L-20,880 L-6,640 L10,640 L28,880 L86,880 L72,600Z" fill="#3a5fa8" stroke="{INK}" stroke-width="6" stroke-linejoin="round"/>
  <path d="M-6,640 L-14,860 M16,650 L40,860" stroke="#2b4a86" stroke-width="5"/>
  <path d="M-96,880 Q-100,850 -70,852 L-18,856 Q-10,880 -12,898 L-100,898Z" fill="#fff" stroke="{INK}" stroke-width="6" stroke-linejoin="round"/>
  <path d="M22,880 Q22,852 52,852 L92,856 Q128,866 130,898 L22,898Z" fill="#fff" stroke="{INK}" stroke-width="6" stroke-linejoin="round"/>
  <path d="M-100,890 L-12,890 M22,890 L130,890" stroke="{RED}" stroke-width="6"/>
  <path d="M-110,380 Q-120,330 -60,312 L60,312 Q120,330 112,390 L104,620 L-100,620Z" fill="#8c929c" stroke="{INK}" stroke-width="6" stroke-linejoin="round"/>
  <path d="M-100,560 L104,560" stroke="{INK}" stroke-width="5"/>
  <path d="M-55,470 L55,470 L50,530 L-50,530Z" fill="#7d838d" stroke="{INK}" stroke-width="5"/>
  <path d="M-22,330 L-26,410 M22,330 L26,410" stroke="#fff" stroke-width="6" stroke-linecap="round"/>'''
    if bag:
        s+=f'''<path d="M70,318 L-120,560" stroke="#e0b21c" stroke-width="22" stroke-linecap="round"/><path d="M70,318 L-120,560" stroke="{INK}" stroke-width="2" stroke-dasharray="10 8"/>
  <path d="M-200,530 L-80,520 L-70,650 L-210,660Z" fill="#f0bd27" stroke="{INK}" stroke-width="6" stroke-linejoin="round"/>
  <path d="M-200,530 L-80,520 L-84,568 L-198,576Z" fill="#d9a417" stroke="{INK}" stroke-width="5"/>
  <path d="M-170,500 L-110,494 L-108,530 L-172,536Z" fill="#fbfbf6" stroke="{INK}" stroke-width="4"/>'''
    if arm=='point':
        s+=f'''<path d="M90,340 Q170,360 230,420 L262,452 L236,478 L196,446 Q150,410 100,400Z" fill="#8c929c" stroke="{INK}" stroke-width="6" stroke-linejoin="round"/>
  <path d="M236,450 Q262,440 282,452 Q300,446 300,462 Q296,476 272,478 L248,482Z" fill="{SKIN}" stroke="{INK}" stroke-width="5" stroke-linejoin="round"/>'''
    elif arm=='phone':
        s+=f'''<path d="M90,340 Q140,380 120,300 L104,250 L70,262 L84,320 Q60,330 70,360Z" fill="#8c929c" stroke="{INK}" stroke-width="6" stroke-linejoin="round"/>
  <rect x="64" y="190" width="40" height="78" rx="8" fill="#22252c" stroke="{INK}" stroke-width="5" transform="rotate(-14 84 230)"/>
  <path d="M70,240 Q92,226 112,244 Q110,268 86,268Z" fill="{SKIN}" stroke="{INK}" stroke-width="5"/>'''
    elif arm=='hold':  # holding a newspaper up
        s+=f'''<path d="M90,340 Q160,330 200,250 L230,190 L196,176 L170,232 Q140,290 100,300Z" fill="#8c929c" stroke="{INK}" stroke-width="6" stroke-linejoin="round"/>
  <g transform="rotate(-20 230 150)"><rect x="180" y="80" width="120" height="150" fill="#fbfbf6" stroke="{INK}" stroke-width="5"/>
  <text x="240" y="118" font-family="Bangers" font-size="30" text-anchor="middle" fill="{INK}">DOMSTAD</text>
  <path d="M196,136 L284,136 M196,154 L284,154 M196,172 L260,172 M196,190 L284,190 M196,208 L250,208" stroke="{INK}" stroke-width="4"/></g>
  <path d="M206,184 Q232,170 246,186 Q240,204 216,204Z" fill="{SKIN}" stroke="{INK}" stroke-width="5"/>'''
    s+=f'''<path d="M-96,350 Q-150,420 -150,520 L-112,524 Q-108,440 -70,390Z" fill="#8c929c" stroke="{INK}" stroke-width="6" stroke-linejoin="round"/>'''
    s+=milan_head(face)+'</g>'
    return s
def save(name,body,bg='#fffdf6'):
    import subprocess
    from PIL import Image
    import os; os.makedirs('out',exist_ok=True); open(f'out/{name}.svg','w').write(page(body,bg))
    subprocess.run(['rsvg-convert','-w','1760',f'out/{name}.svg','-o',f'out/{name}_big.png'],check=True)
    Image.open(f'out/{name}_big.png').resize((880,464),Image.LANCZOS).save(f'out/{name}.png')
