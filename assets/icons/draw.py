"""SVG originals. Use librsvg for reproducible transparent PNG exports."""
from pathlib import Path
from subprocess import run

ROOT = Path(__file__).parent.parent
ink = "#241922"
cream = "#fff2ce"
gold = "#ffce67"

def export(stem, size, drawing, sizes):
    svg = stem.with_suffix('.svg')
    svg.write_text(f'''<svg xmlns="http://www.w3.org/2000/svg" width="{size}" height="{size}" viewBox="0 0 {size} {size}">
<g stroke="{ink}" stroke-linecap="round" stroke-linejoin="round">
{drawing}
</g>
</svg>
''')
    for n in sizes:
        run(['rsvg-convert', '-w', str(n), '-o', f'{stem}-{n}.png', str(svg)], check=True)

# A simpler, separately inked version of the pup for panel sizes.
tray = f'''
<path d="M1.5 9Q1 2 6 3Q11 -1 16 3Q21 2 20.5 9V15L17 16Q11 23 5 16L1.5 15Z" fill="#b2673e" stroke="{cream}" stroke-width="2.6"/>
<path d="M2 10Q1 1 7 3H15Q21 1 20 10" fill="#b2673e" stroke-width="1.5"/>
<path d="M3 12C3 -2 19 -2 19 12" fill="#b3799d" stroke-width="2"/>
<path d="M4 11Q4 6 9 6L8 4L12 6Q17 5 18 11V16Q11 23 4 16Z" fill="{cream}" stroke-width="1.5"/>
<path d="M5 11Q5 7 9 7Q12 8 9 13L5 14Z" fill="#da8951" stroke="none"/>
<path d="M1 10Q1 8 5 8V16Q1 16 1 14ZM21 10Q21 8 17 8V16Q21 16 21 14Z" fill="{gold}" stroke-width="1.7"/>
<path d="M8 11V12M14 11V12M10.5 14.5H11.5L11 15" fill="none" stroke-width="2"/>
'''

for mood, count in [('normal',2), ('low',1), ('high',3), ('muted',0), ('none',0)]:
    if count:
        marks = ''.join(f'M{20-3.5*(count-i-1)} 21V{17-3*i}' for i in range(count))
        badge = f'''<path d="{marks}" stroke-width="5" stroke-linecap="round"/>
<path d="{marks}" stroke-width="2.2" stroke-linecap="butt" stroke="#a5e8bd"/>'''

    elif mood == 'muted':
        badge = '''<path d="M3 20L20 3" stroke-width="4.6"/>
<path d="M3 20L20 3" stroke="#ff9385" stroke-width="2.3"/>'''
    else:
        badge = f'''<circle cx="16.5" cy="16.5" r="4.6" fill="{ink}" stroke="{cream}" stroke-width="1.6"/>
<path d="M14.5 16.5H18.5" stroke="{cream}" stroke-width="1.8"/>'''
    export(ROOT/'tray'/('pawdio-tray-'+mood), 22, tray+badge, [16,22,24,32,44,48,64])

app = f'''
<path d="M4 29Q5 6 14 8L20 10Q32 0 44 10L50 8Q60 6 60 29V40L54 45L50 50L44 51Q32 65 20 51L14 50L10 45L4 40Z" fill="{cream}" stroke="{cream}" stroke-width="6"/>
<path d="M3 35Q3 8 13 8L25 12H39L51 8Q61 8 61 35L51 44H13Z" fill="#a45434" stroke-width="3"/>
<path d="M6 26Q9 7 17 11L21 14L11 22L13 17Z M58 26Q55 7 47 11L43 14L53 22L51 17Z" stroke="none" fill="#e59553"/>
<path d="M9 35C9 -6 55 -6 55 35" fill="#814968" stroke-width="4"/>
<path d="M15 15C22 2 42 2 49 15" fill="none" stroke="#e8a3af" stroke-width="2"/>
<path d="M12 41L12 30Q13 17 27 16L24 11Q30 11 34 15L40 13L39 17Q52 18 52 30V41L55 46H50L51 50L45 51Q32 65 19 51L13 50L14 46H9Z" fill="#f5c38e" stroke-width="3.2"/>
<path d="M14 41V30Q16 19 29 17L27 13Q32 14 34 17L38 15L37 18Q50 20 50 30V41L52 44H46L48 48L42 48Q32 58 22 48H16L18 44H12Z" fill="{cream}" stroke="none"/>
<path d="M14 39V29Q16 19 26 18L23 22L28 21L27 31Q26 39 19 39Z" fill="#d98348" stroke="none"/>
<path d="M28 42Q32 44 36 42C36 52 28 52 28 42Z" fill="#f99082" stroke-width="2"/>
<path d="M26 41Q29 44 32 41Q35 44 38 41" fill="none" stroke-width="1.8"/>
<path d="M30 38H34L32 40Z" stroke-width="2.6"/>
'''
for side in ('', 'translate(64 0) scale(-1 1)'):
    app += f'''
<g transform="{side}">
<rect x="19" y="27" width="7" height="10" rx="3.5" fill="{ink}" stroke="none"/>
<circle cx="21.7" cy="30" r="1.5" fill="#fff" stroke="none"/>
<path d="M19 40H22" stroke="#ff9f80" stroke-width="3"/>
<rect x="7" y="22" width="9" height="22" rx="3" fill="#884869" stroke-width="3"/>
<path d="M10 25H12V39" fill="none" stroke="#da8ca4" stroke-width="2"/>
<rect x="3" y="26" width="7" height="15" rx="3" fill="{gold}" stroke-width="3"/>
</g>'''
export(ROOT/'icons'/'pawdio',64,app,[16,22,24,32,44,48,64,96,128,192,256])
