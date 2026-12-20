import sys; sys.path.insert(0,__import__('os').path.dirname(__import__('os').path.abspath(__file__)))
from lib import *
houses=''
for i,(x,c) in enumerate([(-40,'#e8a46a'),(260,'#d8d0c0'),(560,'#9cc3d8'),(1180,'#e6c96a'),(1480,'#c9a0c8')]):
    houses+=f'<path d="M{x},330 L{x+150},200 L{x+300},330Z" fill="#a83a32" stroke="{INK}" stroke-width="6"/><rect x="{x}" y="330" width="300" height="420" fill="{c}" stroke="{INK}" stroke-width="6"/><rect x="{x+40}" y="390" width="80" height="100" fill="#8fd0ff" stroke="{INK}" stroke-width="5"/><rect x="{x+180}" y="390" width="80" height="100" fill="#8fd0ff" stroke="{INK}" stroke-width="5"/><rect x="{x+110}" y="560" width="80" height="190" fill="#4a3a2e" stroke="{INK}" stroke-width="5"/>'
body=f'''<rect width="{W}" height="{H}" fill="url(#skyblue)"/>
{houses}
<rect x="0" y="750" width="{W}" height="190" fill="#c9c2b4" stroke="{INK}" stroke-width="6"/>
<rect x="0" y="750" width="{W}" height="190" fill="url(#tone)" opacity="0.4"/>
{lines(880,470,70,380,1500,'#ffffff',0.55,9)}
<g transform="translate(-40,0)">
{milan(900,40,0.92,'grin','phone')}
<g transform="translate(900,40) scale(0.92)">
 <path d="M-150,520 L-170,600" stroke="{INK}" stroke-width="4"/><path d="M-150,520 L-120,610" stroke="{INK}" stroke-width="4"/>
 <path d="M-160,500 Q-130,490 -112,512 Q-118,530 -146,532Z" fill="{SKIN}" stroke="{INK}" stroke-width="5"/>
</g>
{boot(640,640,0.6,False,62)}{boot(760,660,0.6,False,72)}
</g>
{bubble(1060,120,640,330,1010,260,["Bram. I found Leon","Goldsmit's boots. I'm","bringing them back.","TODAY."],50)}
{sparkle(600,520,22)}{sparkle(780,470,16)}
'''
save('p4',body)
