"""Builds the QSchEdit / export-tool icon set.

Outputs (beside this script, in ./out):
  QSchIcons.svg                 all four variants in one SVG (2 x 2)
  svg/<Variant>.svg             each variant alone, full detail (256 units)
  ico/<Variant>.ico             16 20 24 32 40 48 64 96 128 256
  png/<Variant>_<size>.png      every size, as stored in the .ico
  IconPreview.png               every size on light and dark backgrounds

Detail levels:
  >= 40 px   full drawing (transistor internals, three-faced pencil, eraser)
  32 px      simplified: Q ring + tail + base bar
  16-24 px   drawn on the pixel grid for that size: 1-px border, whole-pixel
             strokes
  Every variant switches to the SIMPLE drawing (tile + a plain Q, no
  transistor, in its own colours) at SIMPLE_MAX px and below.

Requires: Pillow, plus ONE renderer:
  cairosvg  (pip install cairosvg -- needs the Cairo library on Windows), or
  Inkscape  (1.x; found on PATH or in its default install folder).
See README.md.
"""
import argparse, io, math, os, shutil, struct, subprocess, sys, tempfile
from PIL import Image, ImageDraw, ImageFont

NAVY = '#1A3F7A'; INK = '#0E2850'; WHITE = '#FFFFFF'; PALE = '#CFDBEE'; GREY = '#B4B9C2'

VARIANTS = {
    'Editor_Blue':  dict(kind='editor', tile=NAVY,  border=WHITE, art=WHITE, ink=INK,  lead=GREY),
    'Editor_White': dict(kind='editor', tile=WHITE, border=NAVY,  art=NAVY,  ink=NAVY, lead=NAVY),
    'Export_Blue':  dict(kind='export', tile=NAVY,  border=WHITE, art=NAVY,  ink=INK,  lead=GREY),
    'Export_White': dict(kind='export', tile=WHITE, border=NAVY,  art=NAVY,  ink=NAVY, lead=NAVY),
    'Generic_Blue': dict(kind='generic', tile=NAVY, border=WHITE, art=WHITE, ink=INK,  lead=GREY),
    'Generic_White': dict(kind='generic', tile=WHITE, border=NAVY, art=NAVY,  ink=NAVY, lead=NAVY),
    'Simple_Blue':  dict(kind='simple', tile=NAVY,  border=WHITE, art=WHITE, ink=INK,  lead=GREY),
    'Simple_White': dict(kind='simple', tile=WHITE, border=NAVY,  art=NAVY,  ink=NAVY, lead=NAVY),
}

# At and below this size EVERY variant is drawn as the SIMPLE icon (tile +
# a plain Q, no transistor) in its own colours: the pencil, the page stack
# and the transistor's insides cannot be made out that small. 0 turns it off.
SIMPLE_MAX = 32
SIZES = [256, 128, 96, 64, 48, 40, 32, 24, 20, 16]

# ---------------------------------------------------------------- helpers
def f(v): return f'{v:.2f}'.rstrip('0').rstrip('.')
def line(x1, y1, x2, y2, col, sw, cap='round'):
    return f'<line x1="{f(x1)}" y1="{f(y1)}" x2="{f(x2)}" y2="{f(y2)}" stroke="{col}" stroke-width="{f(sw)}" stroke-linecap="{cap}"/>'
def pt(cx, cy, r, deg, k):
    a = math.radians(deg); return cx + k * r * math.cos(a), cy + k * r * math.sin(a)
def poly(pts, col):
    return '<polygon points="' + ' '.join(f'{f(x)},{f(y)}' for x, y in pts) + f'" fill="{col}"/>'

def tile(v, bw=8):
    h = bw / 2
    return (f'<rect x="{f(8+h)}" y="{f(8+h)}" width="{f(240-bw)}" height="{f(240-bw)}" rx="{f(44-h)}" '
            f'fill="{v["tile"]}" stroke="{v["border"]}" stroke-width="{f(bw)}"/>')

def qtran(cx, cy, r, ring, col, level, thin=None):
    """level: 'full' (all internals) or 'simple' (ring, tail, base bar)."""
    p = [f'<circle cx="{f(cx)}" cy="{f(cy)}" r="{f(r)}" fill="none" stroke="{col}" stroke-width="{f(ring)}"/>']
    t0, t1 = pt(cx, cy, r, 45, 0.72), pt(cx, cy, r, 45, 1.42)
    p.append(line(*t0, *t1, col, ring * 1.1))
    bx = cx - 0.34 * r
    if level != 'full':
        bar = thin if thin else ring * 0.8
        p.append(line(bx, cy - 0.42 * r, bx, cy + 0.42 * r, col, bar, 'butt'))
        return ''.join(p)
    thin = thin or ring * 0.45
    p.append(line(bx, cy - 0.50 * r, bx, cy + 0.50 * r, col, thin * 1.5, 'butt'))   # base bar
    p.append(line(cx - 0.80 * r, cy, bx, cy, col, thin, 'butt'))                     # base lead
    e0 = (bx, cy + 0.22 * r); tip = pt(cx, cy, r, 45, 0.64)
    ang = math.atan2(tip[1] - e0[1], tip[0] - e0[0]); L, W = 0.40 * r, 0.22 * r
    base = (tip[0] - L * math.cos(ang), tip[1] - L * math.sin(ang))
    p.append(line(*e0, *base, col, thin))                                            # emitter, to the arrow
    # collector: the emitter mirrored about the horizontal, ARROW INCLUDED --
    # it runs as far as the arrow's tip, so the two diagonals are the same length
    p.append(line(bx, cy - 0.22 * r, tip[0], 2 * cy - tip[1], col, thin))
    n = (-math.sin(ang), math.cos(ang))
    p.append(poly([tip, (base[0] + W * n[0], base[1] + W * n[1]), (base[0] - W * n[0], base[1] - W * n[1])], col))
    return ''.join(p)

def qplain(cx, cy, r, ring, col):
    """The letter Q alone: the ring and its tail, no transistor."""
    t0, t1 = pt(cx, cy, r, 45, 0.62), pt(cx, cy, r, 45, 1.42)
    return (f'<circle cx="{f(cx)}" cy="{f(cy)}" r="{f(r)}" fill="none" stroke="{col}" stroke-width="{f(ring)}"/>'
            + line(*t0, *t1, col, ring * 1.1))

def pencil(tipx, tipy, length, W, angle, v, sw, level):
    """level: 'full' (faces, band, eraser), 'simple' (band, eraser), 'pixel' (band, no eraser)."""
    fill, ink = WHITE, v['ink']
    cone = W * 1.1
    ferr = W * (0.5 if level == 'full' else 0.6)
    eras = 0 if level == 'pixel' else W * (0.75 if level == 'full' else 0.55)
    body = length - cone - ferr - eras
    g = [f'<g transform="translate({f(tipx)},{f(tipy)}) rotate({angle})">']
    g.append(f'<polygon points="0,0 {f(cone)},{f(-W/2)} {f(cone)},{f(W/2)}" fill="{fill}" stroke="{ink}" stroke-width="{f(sw)}" stroke-linejoin="round"/>')
    k = 0.38 if level == 'full' else 0.5
    g.append(f'<polygon points="0,0 {f(cone*k)},{f(-W*k/2)} {f(cone*k)},{f(W*k/2)}" fill="{v["lead"]}"/>')
    g.append(f'<rect x="{f(cone)}" y="{f(-W/2)}" width="{f(body)}" height="{f(W)}" fill="{fill}" stroke="{ink}" stroke-width="{f(sw)}"/>')
    if level == 'full':
        for s in (-1, 1):
            g.append(line(cone, s * W / 6, cone + body, s * W / 6, ink, sw * 0.6, 'butt'))
    x = cone + body
    g.append(f'<rect x="{f(x)}" y="{f(-W/2)}" width="{f(ferr)}" height="{f(W)}" fill="{GREY}" stroke="{ink}" stroke-width="{f(sw)}"/>')
    if eras:
        g.append(f'<rect x="{f(x+ferr)}" y="{f(-W/2)}" width="{f(eras)}" height="{f(W)}" rx="{f(W*0.25)}" fill="{fill}" stroke="{ink}" stroke-width="{f(sw)}"/>')
    g.append('</g>')
    return ''.join(g)

def page(x, y, w, h, fold, fill, stroke, sw):
    if fold == 0:
        return f'<rect x="{f(x)}" y="{f(y)}" width="{f(w)}" height="{f(h)}" fill="{fill}" stroke="{stroke}" stroke-width="{f(sw)}"/>'
    return (f'<path d="M{f(x)},{f(y)} H{f(x+w-fold)} L{f(x+w)},{f(y+fold)} V{f(y+h)} H{f(x)} Z" fill="{fill}" stroke="{stroke}" stroke-width="{f(sw)}" stroke-linejoin="round"/>'
            f'<path d="M{f(x+w-fold)},{f(y)} V{f(y+fold)} H{f(x+w)}" fill="none" stroke="{stroke}" stroke-width="{f(sw)}" stroke-linejoin="round"/>')

# ---------------------------------------------------------------- drawings
def q_centre(r, ring):
    """The ring centre that puts the Q's bounding box -- ring plus tail
    with its round cap -- in the middle of the 256-unit tile."""
    lo = r + ring / 2                                   # ring, left/top
    hi = max(r + ring / 2, 1.42 * r * math.cos(math.radians(45)) + 0.55 * ring)
    return 128 - (hi - lo) / 2

def body(v, size):
    """The variant's SVG content in 256 units, for a target pixel size."""
    px = 256.0 / size                     # one target pixel, in 256 units
    if size >= 40: level = 'full'
    elif size == 32: level = 'simple'
    else: level = 'pixel'
    b = tile(v, 8 if size >= 48 else max(8, px))          # border: >= 1 px
    kind = v['kind']
    if size <= SIMPLE_MAX: kind = 'simple'
    if kind == 'simple':
        # A plain Q: ring and tail only, in the colour that contrasts with
        # the tile, sized for a generous margin inside the border. Strokes
        # in whole pixels at the small sizes.
        q = v['border']
        if size <= 32:
            ring = {16: 2, 20: 2, 24: 3, 32: 3}.get(size, 2) * px
        else:
            ring = 26
        r = (150 - 1.05 * ring) / 2              # Q's outline about 150 of 256 units
        c = q_centre(r, ring)
        return b + qplain(c, c, r, ring, q)
    if kind == 'generic':
        # The Q in the colour that contrasts with the tile -- the border's
        # (an export icon's own art colour is for its white page, not the tile).
        q = v['border']
        if level == 'full':
            r, ring, lvl, thin = 72, 18, 'full', None
        elif level == 'simple':
            r, ring, lvl, thin = 74, 26, 'simple', None
        else:
            r, ring, lvl = 76, (2 * px if size < 24 else 3 * px), 'pixel'
            thin = px if size < 24 else 1.5 * px
        c = q_centre(r, ring)
        b += qtran(c, c, r, ring, q, lvl, thin=thin)
        return b
    if kind == 'editor':
        if level == 'full':
            b += qtran(92, 104, 64, 16, v['art'], 'full')
            b += pencil(182, 234, 170, 32, -76, v, 4, 'full')
        elif level == 'simple':
            b += qtran(90, 100, 66, 24, v['art'], 'simple')
            b += pencil(182, 236, 172, 42, -76, v, 9, 'simple')
        else:
            ring = round(26 / px) * px if size >= 24 else 2 * px
            b += qtran(88, 98, 64, ring, v['art'], 'pixel', thin=px)
            b += pencil(184, 238, 172, 3 * px if size < 24 else 4 * px, -76, v, px, 'pixel')
    else:
        if level == 'full':
            b += page(74, 26, 146, 176, 30, PALE, v['ink'], 4)
            b += page(40, 54, 148, 178, 32, WHITE, v['ink'], 4)
            b += qtran(112, 146, 52, 12, v['art'], 'full')
        else:
            sw = 8 if level == 'simple' else px
            b += page(72, 26, 148, 176, 0, PALE, v['ink'], sw)
            b += page(38, 54, 156, 180, 0, WHITE, v['ink'], sw)
            if level == 'simple':
                b += qtran(114, 144, 58, 19, v['art'], 'simple')
            else:
                ring = 2 * px if size < 24 else round(26 / px) * px
                b += qtran(114, 144, 58, ring, v['art'], 'pixel', thin=px)
    return b

def svg_doc(content, w=256, h=256, extra=''):
    return (f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 {w} {h}"{extra}>'
            f'{content}</svg>')

# ---------------------------------------------------------------- rendering
RENDERER = None   # set in main(): ('cairo', module) or ('inkscape', exe path)

def find_inkscape():
    exe = shutil.which('inkscape')
    if exe: return exe
    for p in (r'C:\Program Files\Inkscape\bin\inkscape.exe',
              r'C:\Program Files (x86)\Inkscape\bin\inkscape.exe'):
        if os.path.isfile(p): return p
    return None

def choose_renderer(want):
    if want in ('auto', 'cairo'):
        try:
            import cairosvg
            cairosvg.svg2png(bytestring=svg_doc('').encode())   # fails here if Cairo is missing
            return ('cairo', cairosvg)
        except Exception as e:
            if want == 'cairo': sys.exit(f'cairosvg is not usable: {e}')
    exe = find_inkscape()
    if exe: return ('inkscape', exe)
    sys.exit('No SVG renderer found. Install cairosvg (with Cairo) or Inkscape -- see README.md.')

def svg_to_png(svg_text, size):
    kind, tool = RENDERER
    if kind == 'cairo':
        data = tool.svg2png(bytestring=svg_text.encode(), output_width=size, output_height=size)
        return Image.open(io.BytesIO(data)).convert('RGBA')
    with tempfile.TemporaryDirectory() as tmp:
        src, dst = os.path.join(tmp, 'in.svg'), os.path.join(tmp, 'out.png')
        open(src, 'w', encoding='utf-8').write(svg_text)
        subprocess.run([tool, src, '--export-type=png', f'--export-filename={dst}',
                        f'--export-width={size}', f'--export-height={size}'],
                       check=True, capture_output=True)
        return Image.open(dst).convert('RGBA').copy()

def render(v, size):
    return svg_to_png(svg_doc(body(v, size)), size)

# ---------------------------------------------------------------- .ico
def ico_bmp(img):
    """32-bpp BMP entry (with AND mask) for sizes below 256."""
    w, h = img.size
    px = img.tobytes('raw', 'BGRA')
    rows = [px[y * w * 4:(y + 1) * w * 4] for y in range(h)][::-1]
    xor = b''.join(rows)
    mask_stride = ((w + 31) // 32) * 4
    alpha = img.getchannel('A').load()
    mask = bytearray()
    for y in range(h - 1, -1, -1):
        row = bytearray(mask_stride)
        for x in range(w):
            if alpha[x, y] == 0: row[x // 8] |= 0x80 >> (x % 8)
        mask += row
    hdr = struct.pack('<IiiHHIIiiII', 40, w, h * 2, 1, 32, 0, len(xor) + len(mask), 0, 0, 0, 0)
    return hdr + xor + bytes(mask)

def write_ico(path, images):
    entries, blobs = [], []
    for img in images:
        w, h = img.size
        if w >= 256:
            buf = io.BytesIO(); img.save(buf, 'PNG'); data = buf.getvalue()
        else:
            data = ico_bmp(img)
        entries.append((w, h, data))
    offset = 6 + 16 * len(entries)
    out = struct.pack('<HHH', 0, 1, len(entries))
    for w, h, data in entries:
        out += struct.pack('<BBBBHHII', w % 256, h % 256, 0, 0, 1, 32, len(data), offset)
        offset += len(data)
    out += b''.join(d for _, _, d in entries)
    open(path, 'wb').write(out)

# ---------------------------------------------------------------- main
if __name__ == '__main__':
    ap = argparse.ArgumentParser(description='Build the QSchEdit / export-tool icons.')
    ap.add_argument('--out', default=None, help='output folder (default: out, beside this script)')
    ap.add_argument('--renderer', choices=['auto', 'cairo', 'inkscape'], default='auto')
    ap.add_argument('--no-preview', action='store_true', help='skip the preview sheets')
    args = ap.parse_args()
    RENDERER = choose_renderer(args.renderer)
    print(f'Renderer: {RENDERER[0]}')
    here = os.path.dirname(os.path.abspath(__file__))
    out = args.out or os.path.join(here, 'out')
    for d in ('svg', 'ico', 'png'): os.makedirs(os.path.join(out, d), exist_ok=True)

    # combined SVG: 2 x 2, each variant in its own group
    groups = []
    for i, (name, v) in enumerate(VARIANTS.items()):
        x, y = (i % 2) * 288, (i // 2) * 288   # 2 columns
        groups.append(f'<g id="{name}" transform="translate({x},{y})">{body(v, 256)}</g>')
        open(os.path.join(out, 'svg', name + '.svg'), 'w').write(svg_doc(body(v, 256)))
    rows = (len(VARIANTS) + 1) // 2
    open(os.path.join(out, 'QSchIcons.svg'), 'w').write(svg_doc(''.join(groups), 544, rows * 288 - 32))

    renders = {}
    for name, v in VARIANTS.items():
        imgs = [render(v, s) for s in SIZES]
        renders[name] = imgs
        for s, im in zip(SIZES, imgs): im.save(os.path.join(out, 'png', f'{name}_{s}.png'))
        write_ico(os.path.join(out, 'ico', name + '.ico'), sorted(imgs, key=lambda im: im.size[0]))

    if args.no_preview:
        print(f'Done: {out}'); sys.exit(0)

    # preview
    font = None
    for fp in ('DejaVuSans.ttf', 'arial.ttf', '/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf'):
        try: font = ImageFont.truetype(fp, 15); break
        except OSError: pass
    font = font or ImageFont.load_default()
    colw = [s + 14 for s in SIZES]; half = sum(colw) + 20; W = 130 + half * 2; rowh = 290
    sheet = Image.new('RGBA', (W, rowh * len(VARIANTS) + 50), '#FFFFFF'); d = ImageDraw.Draw(sheet)
    d.rectangle([130 + half, 0, W, sheet.height], fill='#202020')
    for x0, c in ((130, '#000'), (130 + half + 10, '#FFF')):
        x = x0
        for s, cw in zip(SIZES, colw): d.text((x, 10), str(s), fill=c, font=font); x += cw
    for r, name in enumerate(VARIANTS):
        y0 = 40 + r * rowh; d.text((10, y0 + 120), name.replace('_', ' '), fill='#000', font=font)
        for x0 in (130, 130 + half + 10):
            x = x0
            for s, cw, im in zip(SIZES, colw, renders[name]):
                sheet.alpha_composite(im, (x, y0 + (256 - s) // 2)); x += cw
    sheet.convert('RGB').save(os.path.join(out, 'IconPreview.png'))

    zoom = Image.new('RGBA', (len(VARIANTS) * 4 * 104 + 20, 2 * 104 + 20), '#FFFFFF'); zd = ImageDraw.Draw(zoom)
    zd.rectangle([0, 112, zoom.width, zoom.height], fill='#202020')
    for row in range(2):
        zx = 10
        for name in VARIANTS:
            for s in (16, 20, 24, 32):
                im = renders[name][SIZES.index(s)]
                zoom.alpha_composite(im.resize((96, 96), Image.NEAREST), (zx, 8 + row * 108)); zx += 104
    zoom.convert('RGB').save(os.path.join(out, 'IconPreview_Small.png'))
    print(f'Done: {out}')
