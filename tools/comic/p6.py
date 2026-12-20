import sys; sys.path.insert(0,__import__('os').path.dirname(__import__('os').path.abspath(__file__)))
from lib import *
def milan_back(x,y,sc):
    return f'''<g transform="translate({x},{y}) scale({sc})">
 <path d="M-62,600 L-78,880 L-20,880 L-6,640 L10,640 L28,880 L86,880 L72,600Z" fill="#3a5fa8" stroke="{INK}" stroke-width="6" stroke-linejoin="round"/>
 <path d="M-110,380 Q-120,330 -60,312 L60,312 Q120,330 112,390 L104,620 L-100,620Z" fill="#8c929c" stroke="{INK}" stroke-width="6" stroke-linejoin="round"/>
 <path d="M-70,316 Q0,380 70,316 Q60,420 0,430 Q-60,420 -70,316Z" fill="#7d838d" stroke="{INK}" stroke-width="5"/>
 <path d="M-96,350 Q-150,420 -150,560 L-112,564 Q-108,440 -70,390Z M96,350 Q150,420 150,560 L112,564 Q108,440 70,390Z" fill="#8c929c" stroke="{INK}" stroke-width="6" stroke-linejoin="round"/>
 <path d="M-120,330 L110,600" stroke="#e0b21c" stroke-width="22" stroke-linecap="round"/>
 <path d="M80,560 L200,550 L210,680 L70,690Z" fill="#f0bd27" stroke="{INK}" stroke-width="6" stroke-linejoin="round"/>
 <path d="M120,560 Q150,500 180,520 Q200,540 170,560" fill="url(#gold)" stroke="{INK}" stroke-width="5"/>
 <path d="M-74,200 Q-80,120 0,112 Q80,120 74,200 Q70,290 0,300 Q-70,290 -74,200Z" fill="#5a3418" stroke="{INK}" stroke-width="6"/>
 <path d="M-74,210 Q-98,206 -94,236 Q-90,256 -70,252 M74,210 Q98,206 94,236 Q90,256 70,252" fill="{SKIN}" stroke="{INK}" stroke-width="5"/>
 <path d="M-80,170 Q-84,84 0,76 Q84,84 80,170 Q0,150 -80,170Z" fill="{RED}" stroke="{INK}" stroke-width="6"/>
 <path d="M-30,168 Q0,150 30,168 L30,186 Q0,176 -30,186Z" fill="#fff" stroke="{INK}" stroke-width="4"/>
 <circle cx="0" cy="78" r="8" fill="#b81920" stroke="{INK}" stroke-width="3"/>
</g>'''
flags=''.join(f'<path d="M{x},180 L{x},90" stroke="{INK}" stroke-width="6"/><path d="M{x},92 Q{x+50},80 {x+90},100 Q{x+50},120 {x},128Z" fill="{RED}" stroke="{INK}" stroke-width="5"/>' for x in (820,1120,1420))
posts=''.join(f'<rect x="{x}" y="520" width="26" height="190" fill="{RED}" stroke="{INK}" stroke-width="5"/>' for x in range(30,1760,150))
bars=''.join(f'<path d="M{x},540 L{x},700" stroke="#555" stroke-width="7"/>' for x in range(20,1760,30))
body=f'''<rect width="{W}" height="{H}" fill="url(#skyblue)"/>
{flags}
<rect x="520" y="180" width="1240" height="380" fill="#fbfbf6" stroke="{INK}" stroke-width="7"/>
<rect x="520" y="300" width="1240" height="40" fill="{RED}" stroke="{INK}" stroke-width="5"/>
<rect x="520" y="360" width="1240" height="16" fill="{RED}"/>
<rect x="640" y="200" width="900" height="84" fill="{RED}" stroke="{INK}" stroke-width="6"/>
<text x="1090" y="262" font-family="Bangers" font-size="60" text-anchor="middle" fill="#fff" letter-spacing="5">FC DOMSTAD TRAINING COMPLEX</text>
''' + ''.join(f'<rect x="{x}" y="400" width="110" height="110" fill="#8fd0ff" stroke="{INK}" stroke-width="5"/>' for x in (580,760,1300,1480,1640)) + f'''
<rect x="960" y="390" width="260" height="170" fill="#55606e" stroke="{INK}" stroke-width="6"/>
<path d="M1090,390 L1090,560" stroke="{INK}" stroke-width="5"/>
<path d="M0,700 L{W},700 L{W},940 L0,940Z" fill="#6c6a66" stroke="{INK}" stroke-width="6"/>
<path d="M0,700 L{W},700 L{W},940 L0,940Z" fill="url(#tone)" opacity="0.5"/>
<path d="M200,820 L360,820 M560,820 L720,820 M920,820 L1080,820 M1280,820 L1440,820 M1640,820 L1760,820" stroke="#fff" stroke-width="14"/>
{bars}
<path d="M0,540 L{W},540 M0,690 L{W},690" stroke="#444" stroke-width="8"/>
{posts}
<!-- guard hut + barrier -->
<rect x="1380" y="470" width="210" height="240" fill="#fbfbf6" stroke="{INK}" stroke-width="6"/>
<rect x="1360" y="450" width="250" height="30" fill="{RED}" stroke="{INK}" stroke-width="5"/>
<rect x="1410" y="510" width="150" height="90" fill="#8fd0ff" stroke="{INK}" stroke-width="5"/>
<circle cx="1490" cy="550" r="26" fill="#d9a77d" stroke="{INK}" stroke-width="4"/><path d="M1462,544 Q1490,510 1518,544" fill="#22252c"/>
<path d="M1474,552 L1484,552 M1496,552 L1506,552" stroke="{INK}" stroke-width="4"/>
<path d="M1460,600 Q1490,570 1520,600" fill="#e8c020" stroke="{INK}" stroke-width="4"/>
<rect x="1150" y="610" width="40" height="100" fill="#444" stroke="{INK}" stroke-width="5"/>
<g transform="rotate(-2 1170 620)"><rect x="560" y="604" width="610" height="30" fill="#fff" stroke="{INK}" stroke-width="5"/>
''' + ''.join(f'<rect x="{x}" y="604" width="50" height="30" fill="{RED}"/>' for x in range(580,1160,100)) + f'''</g>
<rect x="640" y="640" width="200" height="60" rx="8" fill="#fff" stroke="{INK}" stroke-width="5"/>
<text x="740" y="684" font-family="Bangers" font-size="36" text-anchor="middle" fill="{RED}" letter-spacing="3">STAFF ONLY</text>
{milan_back(300,330,0.72)}
{caption(40,36,640,"11:00","The FC Domstad training complex.")}
{bubble(470,400,470,140,370,470,["How hard can it be?"],44)}
{sparkle(1700,140,26)}
'''
save('p6',body)
