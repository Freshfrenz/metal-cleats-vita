import math, random
W,H=1760,928
random.seed(3)
INK='#14161c'
def focus_lines(cx,cy,n=90,r0=260,r1=1400,col='#1a1c22',op=0.55):
    s=''
    for i in range(n):
        a=i/n*2*math.pi+random.uniform(-0.02,0.02)
        w=random.uniform(0.004,0.014)
        r=r0+random.uniform(-40,60)
        p=[(cx+math.cos(a-w)*r1,cy+math.sin(a-w)*r1),(cx+math.cos(a)*r,cy+math.sin(a)*r),(cx+math.cos(a+w)*r1,cy+math.sin(a+w)*r1)]
        s+=f'<path d="M{p[0][0]:.0f},{p[0][1]:.0f} L{p[1][0]:.0f},{p[1][1]:.0f} L{p[2][0]:.0f},{p[2][1]:.0f}Z" fill="{col}" opacity="{op}"/>'
    return s
def sparkle(x,y,s,col='#fff'):
    return f'<path d="M{x},{y-s} Q{x+s*0.15},{y-s*0.15} {x+s},{y} Q{x+s*0.15},{y+s*0.15} {x},{y+s} Q{x-s*0.15},{y+s*0.15} {x-s},{y} Q{x-s*0.15},{y-s*0.15} {x},{y-s}Z" fill="{col}" stroke="{INK}" stroke-width="3"/>'
def boot(x,y,sc,flip=False):
    # side view football boot, toe to the right; origin = heel bottom
    t=f'translate({x},{y}) scale({-sc if flip else sc},{sc})'
    return f'''<g transform="{t}">
    <path d="M0,0 L0,-95 Q2,-130 40,-138 L95,-140 Q120,-118 150,-104 Q215,-84 262,-58 Q300,-38 300,-12 Q298,0 280,0 Z" fill="url(#gold)" stroke="{INK}" stroke-width="6" stroke-linejoin="round"/>
    <path d="M40,-138 Q60,-170 98,-168 L110,-142" fill="url(#gold)" stroke="{INK}" stroke-width="6" stroke-linejoin="round"/>
    <path d="M110,-118 L178,-96 M118,-104 L190,-82 M126,-90 L200,-70" stroke="{INK}" stroke-width="5" stroke-linecap="round"/>
    <path d="M150,-102 L160,-110 M165,-97 L176,-104 M180,-91 L192,-98" stroke="#fff" stroke-width="5" stroke-linecap="round"/>
    <path d="M58,-70 L95,-112 L118,-112 L80,-70Z M96,-70 L133,-112 L156,-112 L118,-70Z" fill="#d8222b" stroke="{INK}" stroke-width="4"/>
    <path d="M-2,-6 L300,-6" stroke="{INK}" stroke-width="10"/>
    <path d="M18,0 l8,22 l16,0 l6,-22 M90,0 l6,20 l14,0 l5,-20 M190,0 l6,20 l14,0 l5,-20 M250,0 l5,18 l13,0 l4,-18" fill="#f4f4f4" stroke="{INK}" stroke-width="4" stroke-linejoin="round"/>
    <path d="M14,-100 Q60,-128 96,-126" stroke="#fff6c8" stroke-width="7" fill="none" stroke-linecap="round" opacity="0.9"/>
    <path d="M160,-80 Q220,-62 270,-36" stroke="#fff6c8" stroke-width="6" fill="none" stroke-linecap="round" opacity="0.8"/>
    </g>'''
svg=f'''<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}">
<defs>
 <linearGradient id="gold" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#fff1a0"/><stop offset="0.45" stop-color="#f5c22e"/><stop offset="1" stop-color="#c98a12"/></linearGradient>
 <linearGradient id="sky" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#ffd9a8"/><stop offset="1" stop-color="#fff3df"/></linearGradient>
 <pattern id="tone" width="14" height="14" patternUnits="userSpaceOnUse" patternTransform="rotate(30)"><circle cx="7" cy="7" r="2.6" fill="{INK}" opacity="0.28"/></pattern>
 <pattern id="tone2" width="10" height="10" patternUnits="userSpaceOnUse" patternTransform="rotate(30)"><circle cx="5" cy="5" r="2.2" fill="{INK}" opacity="0.35"/></pattern>
 <radialGradient id="glow" cx="0.5" cy="0.5" r="0.5"><stop offset="0" stop-color="#fff7c0" stop-opacity="0.95"/><stop offset="1" stop-color="#fff7c0" stop-opacity="0"/></radialGradient>
 <clipPath id="frame"><rect x="14" y="14" width="{W-28}" height="{H-28}"/></clipPath>
</defs>
<rect width="{W}" height="{H}" fill="#fffdf6"/>
<g clip-path="url(#frame)">
 <rect width="{W}" height="{H}" fill="url(#sky)"/>
 <!-- house facade -->
 <rect x="760" y="0" width="1000" height="760" fill="#f6eedc" stroke="{INK}" stroke-width="5"/>
 <rect x="760" y="0" width="1000" height="760" fill="url(#tone)" opacity="0.35"/>
 <path d="M760,0 L760,760" stroke="{INK}" stroke-width="7"/>
 <!-- columns -->
 <rect x="880" y="40" width="70" height="680" fill="#fbf7ee" stroke="{INK}" stroke-width="5"/>
 <rect x="1570" y="40" width="70" height="680" fill="#fbf7ee" stroke="{INK}" stroke-width="5"/>
 <rect x="898" y="40" width="10" height="680" fill="url(#tone2)"/>
 <!-- door -->
 <path d="M1040,700 L1040,170 Q1040,90 1260,90 Q1480,90 1480,170 L1480,700Z" fill="#245a3c" stroke="{INK}" stroke-width="7"/>
 <path d="M1260,92 L1260,700" stroke="{INK}" stroke-width="5"/>
 <rect x="1080" y="220" width="150" height="200" rx="8" fill="#2e6c49" stroke="{INK}" stroke-width="4"/>
 <rect x="1290" y="220" width="150" height="200" rx="8" fill="#2e6c49" stroke="{INK}" stroke-width="4"/>
 <rect x="1080" y="460" width="150" height="200" rx="8" fill="#2e6c49" stroke="{INK}" stroke-width="4"/>
 <rect x="1290" y="460" width="150" height="200" rx="8" fill="#2e6c49" stroke="{INK}" stroke-width="4"/>
 <circle cx="1235" cy="440" r="13" fill="#f2c33a" stroke="{INK}" stroke-width="4"/>
 <circle cx="1285" cy="440" r="13" fill="#f2c33a" stroke="{INK}" stroke-width="4"/>
 <rect x="1200" y="300" width="120" height="44" rx="6" fill="#f2c33a" stroke="{INK}" stroke-width="4"/>
 <text x="1260" y="333" font-family="Bangers" font-size="34" text-anchor="middle" fill="{INK}">10</text>
 <path d="M1040,100 L1040,700" stroke="url(#tone2)" stroke-width="40" opacity="0.5"/>
 <!-- steps -->
 <rect x="960" y="700" width="600" height="46" fill="#e7e1d4" stroke="{INK}" stroke-width="5"/>
 <rect x="900" y="746" width="720" height="50" fill="#ddd6c6" stroke="{INK}" stroke-width="5"/>
 <rect x="840" y="796" width="840" height="140" fill="#cfc7b4" stroke="{INK}" stroke-width="5"/>
 <rect x="840" y="796" width="840" height="140" fill="url(#tone)" opacity="0.6"/>
 <!-- path and lawn on the left -->
 <path d="M0,640 L760,600 L760,940 L0,940Z" fill="#6cc04a" stroke="{INK}" stroke-width="5"/>
 <path d="M0,640 L760,600 L760,940 L0,940Z" fill="url(#tone)" opacity="0.4"/>
 <path d="M300,940 L560,612 L840,600 L840,940Z" fill="#efd7b0" stroke="{INK}" stroke-width="5"/>
 <path d="M520,700 L840,690 M460,780 L840,770 M390,870 L840,860" stroke="{INK}" stroke-width="3" opacity="0.5"/>
 <!-- hedge -->
 <path d="M0,640 Q30,560 90,580 Q130,520 200,560 Q250,510 320,560 Q380,520 430,575 Q490,540 540,600 L540,630 L0,660Z" fill="#2f8a3a" stroke="{INK}" stroke-width="5"/>
 <!-- focus lines + glow around the boots -->
 {focus_lines(1255,690,110,230,1500,'#ffffff',0.55)}
 <ellipse cx="1255" cy="690" rx="330" ry="190" fill="url(#glow)"/>
 <!-- boots on the top step -->
 <ellipse cx="1250" cy="748" rx="270" ry="22" fill="{INK}" opacity="0.25"/>
 {boot(1015,738,0.82)}
 {boot(1210,746,0.92)}
 <!-- tag on a string -->
 <path d="M1320,640 Q1380,640 1420,690" stroke="{INK}" stroke-width="4" fill="none"/>
 <g transform="rotate(-8 1470 720)"><rect x="1405" y="688" width="150" height="72" rx="6" fill="#fff" stroke="{INK}" stroke-width="5"/>
 <circle cx="1420" cy="702" r="6" fill="none" stroke="{INK}" stroke-width="3"/>
 <text x="1482" y="722" font-family="Bangers" font-size="28" text-anchor="middle" fill="{INK}">L. GOLDSMIT</text>
 <text x="1482" y="752" font-family="Bangers" font-size="28" text-anchor="middle" fill="#d8222b">10</text></g>
 {sparkle(1080,560,34)}{sparkle(1440,600,26)}{sparkle(1180,520,18)}{sparkle(1370,520,40)}{sparkle(1530,650,16)}
 <!-- MILAN -->
 <g transform="translate(450,72) scale(0.92)">
  <ellipse cx="0" cy="905" rx="150" ry="20" fill="{INK}" opacity="0.25"/>
  <!-- legs -->
  <path d="M-62,600 L-78,880 L-20,880 L-6,640 L10,640 L28,880 L86,880 L72,600Z" fill="#3a5fa8" stroke="{INK}" stroke-width="6" stroke-linejoin="round"/>
  <path d="M-6,640 L-14,860 M16,650 L40,860" stroke="#2b4a86" stroke-width="5"/>
  <!-- sneakers -->
  <path d="M-96,880 Q-100,850 -70,852 L-18,856 Q-10,880 -12,898 L-100,898Z" fill="#fff" stroke="{INK}" stroke-width="6" stroke-linejoin="round"/>
  <path d="M22,880 Q22,852 52,852 L92,856 Q128,866 130,898 L22,898Z" fill="#fff" stroke="{INK}" stroke-width="6" stroke-linejoin="round"/>
  <path d="M-100,890 L-12,890 M22,890 L130,890" stroke="#d8222b" stroke-width="6"/>
  <!-- hoodie body -->
  <path d="M-110,380 Q-120,330 -60,312 L60,312 Q120,330 112,390 L104,620 L-100,620Z" fill="#8c929c" stroke="{INK}" stroke-width="6" stroke-linejoin="round"/>
  <path d="M-100,560 L104,560" stroke="{INK}" stroke-width="5"/>
  <path d="M-70,600 L-70,620 M70,600 L70,620" stroke="{INK}" stroke-width="4"/>
  <path d="M-55,470 L55,470 L50,530 L-50,530Z" fill="#7d838d" stroke="{INK}" stroke-width="5"/>
  <path d="M-110,380 L-104,610" fill="none" stroke="url(#tone2)" stroke-width="40" opacity="0.6"/>
  <!-- strings of the hood -->
  <path d="M-22,330 L-26,410 M22,330 L26,410" stroke="#fff" stroke-width="6" stroke-linecap="round"/>
  <!-- newspaper bag strap + bag -->
  <path d="M70,318 L-120,560" stroke="#e0b21c" stroke-width="22" stroke-linecap="round"/>
  <path d="M70,318 L-120,560" stroke="{INK}" stroke-width="2" stroke-dasharray="10 8"/>
  <path d="M-200,530 L-80,520 L-70,650 L-210,660Z" fill="#f0bd27" stroke="{INK}" stroke-width="6" stroke-linejoin="round"/>
  <path d="M-200,530 L-80,520 L-84,568 L-198,576Z" fill="#d9a417" stroke="{INK}" stroke-width="5"/>
  <path d="M-170,500 L-110,494 L-108,530 L-172,536Z" fill="#fbfbf6" stroke="{INK}" stroke-width="4"/>
  <path d="M-160,508 L-120,505 M-160,518 L-118,515" stroke="{INK}" stroke-width="3"/>
  <!-- arms: left arm points at the boots, right arm hangs with a newspaper -->
  <path d="M90,340 Q170,360 230,420 L262,452 L236,478 L196,446 Q150,410 100,400Z" fill="#8c929c" stroke="{INK}" stroke-width="6" stroke-linejoin="round"/>
  <path d="M236,450 Q262,440 282,452 Q300,446 300,462 Q296,476 272,478 L248,482Z" fill="#f2c29a" stroke="{INK}" stroke-width="5" stroke-linejoin="round"/>
  <path d="M-96,350 Q-150,420 -150,520 L-112,524 Q-108,440 -70,390Z" fill="#8c929c" stroke="{INK}" stroke-width="6" stroke-linejoin="round"/>
  <!-- neck + head -->
  <path d="M-24,290 L24,290 L22,320 L-22,320Z" fill="#e8b48c" stroke="{INK}" stroke-width="5"/>
  <path d="M-80,200 Q-86,120 -10,108 Q70,104 84,180 Q92,250 60,282 Q20,312 -24,306 Q-74,296 -80,200Z" fill="#f4c9a2" stroke="{INK}" stroke-width="6"/>
  <!-- ear -->
  <path d="M-80,200 Q-104,196 -100,226 Q-96,250 -74,246" fill="#f4c9a2" stroke="{INK}" stroke-width="5"/>
  <!-- hair under the cap -->
  <path d="M-82,186 Q-92,150 -70,138 L-60,170 L-50,140 L-40,168 Z" fill="#5a3418" stroke="{INK}" stroke-width="4" stroke-linejoin="round"/>
  <!-- red cap, peak forward (towards the boots) -->
  <path d="M-86,170 Q-90,84 0,74 Q80,70 90,150 L90,164 Q0,150 -86,170Z" fill="#d8222b" stroke="{INK}" stroke-width="6" stroke-linejoin="round"/>
  <path d="M60,150 Q150,138 178,160 Q150,178 82,172Z" fill="#b81920" stroke="{INK}" stroke-width="6" stroke-linejoin="round"/>
  <path d="M-30,80 Q-10,110 -8,158" stroke="{INK}" stroke-width="3" fill="none"/>
  <circle cx="0" cy="76" r="8" fill="#b81920" stroke="{INK}" stroke-width="3"/>
  <path d="M-80,120 Q-60,96 -30,88" stroke="#ff7c7c" stroke-width="6" fill="none" stroke-linecap="round"/>
  <!-- face: big surprised manga eyes looking right -->
  <ellipse cx="22" cy="208" rx="17" ry="26" fill="#fff" stroke="{INK}" stroke-width="4"/>
  <ellipse cx="66" cy="206" rx="15" ry="24" fill="#fff" stroke="{INK}" stroke-width="4"/>
  <ellipse cx="28" cy="210" rx="8" ry="12" fill="{INK}"/><ellipse cx="71" cy="208" rx="7" ry="11" fill="{INK}"/>
  <circle cx="31" cy="204" r="3" fill="#fff"/><circle cx="74" cy="202" r="3" fill="#fff"/>
  <path d="M2,172 Q22,160 40,170 M52,170 Q68,160 84,170" stroke="{INK}" stroke-width="5" fill="none" stroke-linecap="round"/>
  <path d="M72,236 Q82,248 74,256" stroke="{INK}" stroke-width="4" fill="none"/>
  <ellipse cx="50" cy="272" rx="12" ry="15" fill="#7a1d1d" stroke="{INK}" stroke-width="4"/>
  <path d="M-10,250 L4,246 M-14,262 L0,258" stroke="#e8857a" stroke-width="4" stroke-linecap="round"/>
  <!-- sweat drop + surprise marks -->
  <path d="M-60,140 Q-52,124 -44,140 Q-44,152 -52,152 Q-60,152 -60,140Z" fill="#bfe6ff" stroke="{INK}" stroke-width="3"/>
  <path d="M120,96 L140,40 M150,118 L196,74 M160,150 L216,140" stroke="{INK}" stroke-width="8" stroke-linecap="round"/>
 </g>
 <!-- SFX -->
 <text x="1250" y="500" font-family="Bangers" font-size="110" text-anchor="middle" fill="#f5c22e" stroke="{INK}" stroke-width="7" paint-order="stroke" transform="rotate(-6 1250 500)" letter-spacing="6">SHIIING!</text>
 <!-- caption -->
 <g transform="translate(990,0)"><rect x="40" y="36" width="690" height="150" fill="#fff8d6" stroke="{INK}" stroke-width="6"/>
 <text x="64" y="84" font-family="Bangers" font-size="34" fill="#d8222b" letter-spacing="2">SATURDAY, 07:41</text>
 <text x="64" y="128" font-family="Comic Neue" font-weight="bold" font-size="36" fill="{INK}">On the doorstep of the biggest house</text>
 <text x="64" y="168" font-family="Comic Neue" font-weight="bold" font-size="36" fill="{INK}">in Domstad: a pair of golden boots.</text></g>
</g>
<rect x="14" y="14" width="{W-28}" height="{H-28}" fill="none" stroke="{INK}" stroke-width="12"/>
</svg>'''
import os; os.makedirs('out',exist_ok=True); open('out/p2.svg','w').write(svg)
