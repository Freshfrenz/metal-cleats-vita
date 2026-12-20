import sys; sys.path.insert(0,__import__('os').path.dirname(__import__('os').path.abspath(__file__)))
from lib import *
def bram_head():
    return f'''<path d="M-24,290 L24,290 L22,320 L-22,320Z" fill="#e8b48c" stroke="{INK}" stroke-width="5"/>
  <path d="M-80,200 Q-86,120 -10,108 Q70,104 84,180 Q92,250 60,282 Q20,312 -24,306 Q-74,296 -80,200Z" fill="{SKIN}" stroke="{INK}" stroke-width="6"/>
  <path d="M-80,200 Q-104,196 -100,226 Q-96,250 -74,246" fill="{SKIN}" stroke="{INK}" stroke-width="5"/>
  <path d="M-88,190 L-110,120 L-70,140 L-74,70 L-30,112 L-10,50 L20,104 L56,56 L60,112 L104,90 L84,150 Q40,128 -10,140 Q-60,150 -88,190Z" fill="#f2d060" stroke="{INK}" stroke-width="6" stroke-linejoin="round"/>
  <circle cx="24" cy="206" r="28" fill="#fff" stroke="{INK}" stroke-width="5"/><circle cx="74" cy="204" r="24" fill="#fff" stroke="{INK}" stroke-width="5"/>
  <circle cx="30" cy="206" r="5" fill="{INK}"/><circle cx="78" cy="204" r="5" fill="{INK}"/>
  <path d="M50,206 L50,206" stroke="{INK}"/>
  <path d="M-4,160 Q20,140 46,156 M56,154 Q76,140 96,156" stroke="{INK}" stroke-width="6" fill="none" stroke-linecap="round"/>
  <path d="M20,258 Q54,244 86,258 Q88,300 54,304 Q20,300 20,258Z" fill="#7a1d1d" stroke="{INK}" stroke-width="5"/>
  <path d="M34,286 Q54,276 74,290" fill="#e8857a" stroke="none"/>
  <circle cx="-30" cy="236" r="3" fill="#c8845a"/><circle cx="-18" cy="246" r="3" fill="#c8845a"/><circle cx="-38" cy="250" r="3" fill="#c8845a"/>'''
body=f'''<rect width="{W}" height="{H}" fill="url(#room)"/>
<rect width="{W}" height="{H}" fill="url(#tone)" opacity="0.25"/>
<!-- poster of Leon on the wall -->
<g transform="rotate(4 1450 260)"><rect x="1290" y="90" width="320" height="360" fill="#fff" stroke="{INK}" stroke-width="6"/>
<rect x="1310" y="110" width="280" height="250" fill="{RED}"/>
<circle cx="1450" cy="200" r="52" fill="#d9a77d" stroke="{INK}" stroke-width="5"/><circle cx="1432" cy="200" r="6" fill="{INK}"/><circle cx="1468" cy="200" r="6" fill="{INK}"/><path d="M1428,226 Q1450,244 1472,226" stroke="{INK}" stroke-width="5" fill="none" stroke-linecap="round"/><path d="M1398,190 Q1450,120 1502,190 Q1490,150 1450,148 Q1410,150 1398,190Z" fill="#2a1a10"/>
<path d="M1370,360 Q1380,270 1450,262 Q1520,270 1530,360Z" fill="#fff" stroke="{INK}" stroke-width="5"/><text x="1450" y="340" font-family="Bangers" font-size="54" text-anchor="middle" fill="{RED}">10</text>
<text x="1450" y="420" font-family="Bangers" font-size="52" text-anchor="middle" fill="{INK}" letter-spacing="3">GOLDSMIT</text></g>
<!-- desk with screen -->
<rect x="1150" y="560" width="600" height="40" fill="#8a5a34" stroke="{INK}" stroke-width="6"/>
<rect x="1200" y="600" width="30" height="340" fill="#6a4226" stroke="{INK}" stroke-width="5"/>
<rect x="1300" y="420" width="320" height="140" fill="#22252c" stroke="{INK}" stroke-width="6"/><rect x="1316" y="436" width="288" height="108" fill="#4ec26a"/>
<path d="M1316,490 L1604,490 M1460,436 L1460,544" stroke="#fff" stroke-width="4"/><circle cx="1460" cy="490" r="26" fill="none" stroke="#fff" stroke-width="4"/>
<!-- floor -->
<path d="M0,800 L{W},760 L{W},940 L0,940Z" fill="#b07a48" stroke="{INK}" stroke-width="6"/>
<path d="M0,800 L{W},760 L{W},940 L0,940Z" fill="url(#tone)" opacity="0.35"/>
{lines(700,520,80,330,1500,'#ffffff',0.7,11)}
<!-- tipping gaming chair -->
<g transform="translate(720,760) rotate(-32)">
 <rect x="-150" y="-420" width="210" height="330" rx="40" fill="#1e2230" stroke="{INK}" stroke-width="7"/>
 <rect x="-120" y="-390" width="150" height="270" rx="30" fill="{RED}" stroke="{INK}" stroke-width="5"/>
 <rect x="-170" y="-110" width="300" height="60" rx="20" fill="#1e2230" stroke="{INK}" stroke-width="7"/>
 <path d="M-20,-50 L-20,60 M-110,70 L80,70" stroke="{INK}" stroke-width="16" stroke-linecap="round"/>
 <circle cx="-110" cy="80" r="16" fill="#333" stroke="{INK}" stroke-width="4"/><circle cx="80" cy="80" r="16" fill="#333" stroke="{INK}" stroke-width="4"/>
</g>
<!-- Bram falling backwards -->
<g transform="translate(700,420) rotate(-34) scale(0.95)">
 <path d="M-62,560 L-140,760 L-80,790 L-10,600 L20,600 L120,770 L170,730 L82,560Z" fill="#2c2f3a" stroke="{INK}" stroke-width="6" stroke-linejoin="round"/>
 <path d="M-150,750 L-90,790 L-100,820 L-170,790Z M110,760 L170,720 L196,750 L140,800Z" fill="#fff" stroke="{INK}" stroke-width="6"/>
 <path d="M-110,380 Q-120,330 -60,312 L60,312 Q120,330 112,390 L104,580 L-100,580Z" fill="{RED}" stroke="{INK}" stroke-width="6" stroke-linejoin="round"/>
 <path d="M-108,440 L110,440" stroke="#fff" stroke-width="18"/><path d="M-108,440 L110,440" stroke="{INK}" stroke-width="2"/>
 <path d="M90,350 Q200,280 250,190 L280,210 Q240,310 110,400Z" fill="{RED}" stroke="{INK}" stroke-width="6" stroke-linejoin="round"/>
 <path d="M250,180 Q280,160 296,186 Q290,214 266,214Z" fill="{SKIN}" stroke="{INK}" stroke-width="5"/>
 <rect x="262" y="120" width="40" height="76" rx="8" fill="#22252c" stroke="{INK}" stroke-width="5" transform="rotate(30 282 158)"/>
 <path d="M-96,350 Q-200,330 -250,240 L-220,222 Q-180,290 -80,300Z" fill="{RED}" stroke="{INK}" stroke-width="6" stroke-linejoin="round"/>
 <path d="M-256,230 Q-280,204 -256,190 Q-230,196 -226,222Z" fill="{SKIN}" stroke="{INK}" stroke-width="5"/>
 {bram_head()}
</g>
<!-- flying controller and cereal -->
<g transform="translate(300,330) rotate(-30)"><path d="M-70,-30 Q-90,40 -50,50 Q-20,40 0,20 Q20,40 50,50 Q90,40 70,-30 Q0,-50 -70,-30Z" fill="#2a2d38" stroke="{INK}" stroke-width="6"/><circle cx="40" cy="-8" r="8" fill="{RED}"/><circle cx="-40" cy="-8" r="10" fill="#555"/></g>
<g transform="translate(1040,260) rotate(28)"><path d="M-70,0 Q-60,60 0,64 Q60,60 70,0Z" fill="#fff" stroke="{INK}" stroke-width="6"/><ellipse cx="0" cy="0" rx="70" ry="16" fill="#fffbe8" stroke="{INK}" stroke-width="5"/></g>
''' + ''.join(f'<circle cx="{x}" cy="{y}" r="{r}" fill="#f0c060" stroke="{INK}" stroke-width="3"/>' for x,y,r in [(980,200,12),(1100,180,10),(1010,140,9),(1140,240,11),(1070,120,8)]) + f'''
<path d="M960,300 Q990,250 1040,240" stroke="#fff" stroke-width="16" fill="none" stroke-linecap="round"/>
{bubble(1140,130,520,250,960,330,["YOU'RE GOING","TO WHAT?!"],76,True) if False else ''}
{bubble(80,560,560,300,470,430,["YOU'RE GOING","TO WHAT?!"],80,True)}
{caption(40,36,520,"MEANWHILE","At Bram's place.")}
'''
save('p5',body)
