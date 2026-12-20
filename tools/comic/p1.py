import sys; sys.path.insert(0,__import__('os').path.dirname(__import__('os').path.abspath(__file__)))
from lib import *
def bike(x,y,sc=1):
    t=f'translate({x},{y}) scale({sc})'
    w=lambda cx: f'<circle cx="{cx}" cy="0" r="105" fill="none" stroke="{INK}" stroke-width="12"/><circle cx="{cx}" cy="0" r="92" fill="none" stroke="#555" stroke-width="3"/>'+''.join(f'<path d="M{cx},0 L{cx+92*math.cos(a/8*math.pi):.0f},{92*math.sin(a/8*math.pi):.0f}" stroke="#777" stroke-width="2"/>' for a in range(16))+f'<circle cx="{cx}" cy="0" r="10" fill="{INK}"/>'
    s=f'<g transform="{t}">'+w(-170)+w(170)
    s+=f'''<path d="M-170,0 L-40,-10 L60,-150 L-70,-150 Z M-40,-10 L-80,-175 M60,-150 L170,0 M60,-150 L80,-210" fill="none" stroke="{RED}" stroke-width="16" stroke-linejoin="round"/>
    <path d="M-110,-180 L-40,-182" stroke="{INK}" stroke-width="18" stroke-linecap="round"/>
    <path d="M60,-215 Q90,-230 120,-215" stroke="{INK}" stroke-width="10" fill="none" stroke-linecap="round"/>
    <rect x="110" y="-190" width="130" height="80" fill="#c9a26a" stroke="{INK}" stroke-width="6"/>
    <path d="M110,-160 L240,-160 M110,-130 L240,-130 M150,-190 L150,-110 M195,-190 L195,-110" stroke="{INK}" stroke-width="3"/>
    <circle cx="-40" cy="-10" r="18" fill="#444" stroke="{INK}" stroke-width="4"/></g>'''
    return s
body=f'''<rect width="{W}" height="{H}" fill="url(#sky)"/>
{lines(260,140,60,120,1500,'#ffffff',0.5,4)}
<circle cx="260" cy="140" r="90" fill="#ffe27a" stroke="{INK}" stroke-width="6"/>
<!-- mansion -->
<path d="M780,330 L1270,120 L1760,330Z" fill="#c0392b" stroke="{INK}" stroke-width="7" stroke-linejoin="round"/>
<path d="M780,330 L1270,120 L1760,330Z" fill="url(#tone)" opacity="0.5"/>
<rect x="820" y="330" width="960" height="430" fill="#f6eedc" stroke="{INK}" stroke-width="7"/>
<rect x="820" y="330" width="960" height="430" fill="url(#tone)" opacity="0.3"/>
''' + ''.join(f'<rect x="{x}" y="{y}" width="90" height="120" fill="#8fd0ff" stroke="{INK}" stroke-width="5"/><path d="M{x+45},{y} L{x+45},{y+120} M{x},{y+60} L{x+90},{y+60}" stroke="{INK}" stroke-width="4"/><path d="M{x+10},{y+100} L{x+40},{y+70}" stroke="#fff" stroke-width="6"/>' for x in (870,1010,1500,1640) for y in (380,560)) + f'''
<path d="M1190,760 L1190,470 Q1190,410 1270,410 Q1350,410 1350,470 L1350,760Z" fill="#245a3c" stroke="{INK}" stroke-width="7"/>
<circle cx="1330" cy="610" r="10" fill="#f2c33a" stroke="{INK}" stroke-width="4"/>
<rect x="1150" y="360" width="240" height="40" fill="#fbf7ee" stroke="{INK}" stroke-width="5"/>
<text x="1270" y="391" font-family="Bangers" font-size="32" text-anchor="middle" fill="{INK}" letter-spacing="3">VILLA DOMSTAD</text>
<!-- garden wall + gate -->
<path d="M700,760 L1760,760 L1760,800 L700,800Z" fill="#e0d6c2" stroke="{INK}" stroke-width="6"/>
<rect x="680" y="560" width="70" height="250" fill="#e9e1cf" stroke="{INK}" stroke-width="6"/>
<circle cx="715" cy="545" r="30" fill="#f2c33a" stroke="{INK}" stroke-width="6"/>
<!-- street and pavement -->
<rect x="0" y="800" width="{W}" height="140" fill="#b9b3a7" stroke="{INK}" stroke-width="6"/>
<rect x="0" y="800" width="{W}" height="140" fill="url(#tone)" opacity="0.45"/>
<path d="M0,690 Q80,620 160,660 Q240,600 330,650 Q420,610 500,660 Q580,630 680,670 L680,800 L0,800Z" fill="#2f8a3a" stroke="{INK}" stroke-width="6"/>
<path d="M0,690 Q80,620 160,660 Q240,600 330,650 Q420,610 500,660 Q580,630 680,670 L680,800 L0,800Z" fill="url(#tone)" opacity="0.35"/>
{bike(240,820,0.95)}
{milan(560,90,0.85,'grin','hold')}
{caption(40,36,720,"SATURDAY, 07:40","The last newspaper of the round","goes to the biggest house in Domstad.")}
<path d="M1000,250 q16,-14 32,0 q16,-14 32,0" stroke="{INK}" stroke-width="5" fill="none"/>
<path d="M1500,200 q12,-10 24,0 q12,-10 24,0" stroke="{INK}" stroke-width="5" fill="none"/>
'''
save('p1',body)
