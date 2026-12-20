import sys; sys.path.insert(0,__import__('os').path.dirname(__import__('os').path.abspath(__file__)))
from lib import *
body=f'''<rect width="{W}" height="{H}" fill="#fff3c4"/>
{lines(1180,470,140,300,1700,INK,0.9,7)}
<ellipse cx="1180" cy="470" rx="420" ry="300" fill="url(#glow)"/>
{boot(930,640,1.55,False,-14)}
<path d="M1150,330 Q1210,300 1260,340" stroke="{INK}" stroke-width="5" fill="none"/>
<g transform="rotate(8 1330 430)">
 <rect x="1180" y="360" width="330" height="170" rx="12" fill="#fff" stroke="{INK}" stroke-width="7"/>
 <circle cx="1210" cy="390" r="10" fill="none" stroke="{INK}" stroke-width="4"/>
 <rect x="1196" y="376" width="298" height="138" rx="8" fill="none" stroke="{INK}" stroke-width="3" stroke-dasharray="12 8"/>
 <text x="1345" y="448" font-family="Bangers" font-size="62" text-anchor="middle" fill="{INK}" letter-spacing="3">L. GOLDSMIT</text>
 <text x="1345" y="508" font-family="Bangers" font-size="56" text-anchor="middle" fill="{RED}" letter-spacing="3">\u2605 10 \u2605</text>
</g>
{sparkle(1560,300,40)}{sparkle(1640,560,26)}{sparkle(1090,330,22)}
<!-- Milan close-up -->
<g transform="translate(330,250) scale(1.75)">
 <path d="M-140,330 Q-120,300 -60,312 L60,312 Q120,330 140,360 L150,420 L-150,420Z" fill="#8c929c" stroke="{INK}" stroke-width="5"/>
 <path d="M-22,330 L-26,400 M22,330 L26,400" stroke="#fff" stroke-width="5" stroke-linecap="round"/>
 {milan_head('shock')}
</g>

<!-- falling bike -->
<g transform="translate(1460,905) rotate(16) scale(0.9)">
 <circle cx="-170" cy="0" r="105" fill="none" stroke="{INK}" stroke-width="12"/><circle cx="170" cy="0" r="105" fill="none" stroke="{INK}" stroke-width="12"/>
 <path d="M-170,0 L-40,-10 L60,-150 L-70,-150 Z M60,-150 L170,0" fill="none" stroke="{RED}" stroke-width="16" stroke-linejoin="round"/>
</g>
{sfx(1250,770,"KLANG!",92,8,'#ffffff')}{caption(40,36,640,"THEN","The name inside. Milan nearly","drops his bike.")}
'''
save('p3',body)
