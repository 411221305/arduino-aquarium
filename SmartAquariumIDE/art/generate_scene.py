"""Generate the RGB565 aquarium artwork and a preview. Requires Pillow."""
from pathlib import Path
import math
import random
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]
W, H, S = 176, 220, 3
rng = random.Random(47)


def rgb565(c):
    r, g, b = c[:3]
    return ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)


def rgb888(n):
    return (((n >> 11) & 31) * 255 // 31, ((n >> 5) & 63) * 255 // 63, (n & 31) * 255 // 31)


def quantize(im):
    out = Image.new("RGB", im.size)
    out.putdata([rgb888(rgb565(c)) for c in im.convert("RGB").getdata()])
    return out


def mix(a, b, t):
    t = max(0, min(1, t))
    return tuple(round(x + (y - x) * t) for x, y in zip(a, b))


def sand_y(x):
    return 177 + 4 * math.sin(x * .055 + .5) + 2 * math.sin(x * .12)


def water(x, y):
    depth = max(0, min(1, (y - 20) / 160))
    c = mix((23, 155, 177), (5, 41, 79), depth ** .75)
    # Slanted shafts of light, strongest near the surface.
    beam = 0
    for start, width in ((18, 8), (43, 13), (79, 7), (110, 16), (151, 8)):
        center = start - .24 * (y - 20)
        beam += max(0, 1 - abs(x - center) / (width + .045 * max(0, y - 20)))
    c = mix(c, (122, 234, 214), min(.32, beam * .30 * (1 - depth)))
    # Soft caustic lines fade with depth.
    caustic = max(0, math.sin(x*.31 + y*.19 + 1.8*math.sin(y*.13-x*.07)))**12
    c = mix(c, (133, 232, 218), caustic * .12 * (1-depth)**2)
    if x < 5 or x > W - 6:
        c = mix(c, (5, 35, 64), .26)
    return c


base = Image.new("RGB", (W, H))
pixels = base.load()
for y in range(H):
    for x in range(W):
        if y >= sand_y(x) and y < 203:
            depth = min(1, (y - sand_y(x)) / 28)
            c = mix((166, 145, 104), (91, 78, 70), depth)
            ripple = max(0, math.sin(x*.31+y*.8+math.sin(x*.12)))**8
            grain = rng.randrange(-10, 11) + round(14*ripple)
            c = tuple(max(0, min(255, v + grain)) for v in c)
        else:
            c = water(x, y)
        pixels[x, y] = c

im = base.resize((W * S, H * S), Image.Resampling.BICUBIC)
d = ImageDraw.Draw(im)


def pts(points):
    return [(round(x * S), round(y * S)) for x, y in points]


def line(points, color, width=1):
    d.line(pts(points), fill=color, width=max(1, round(width * S)), joint="curve")


def poly(points, color):
    d.polygon(pts(points), fill=color)


def ellipse(box, color, outline=None, width=1):
    d.ellipse(tuple(round(v * S) for v in box), fill=color, outline=outline,
              width=max(1, round(width * S)))


def bezier(a, b, c, e, n=28):
    return [((1-t)**3*a[0]+3*(1-t)**2*t*b[0]+3*(1-t)*t*t*c[0]+t**3*e[0],
             (1-t)**3*a[1]+3*(1-t)**2*t*b[1]+3*(1-t)*t*t*c[1]+t**3*e[1])
            for t in (i/n for i in range(n+1))]


def leaf(root, tip, bend, width, color, vein):
    rx, ry = root
    tx, ty = tip
    mx, my = (rx + tx) / 2 + bend, (ry + ty) / 2
    edge1 = bezier(root, (mx-width, my-3), (tx-width*.4, ty+3), tip, 12)
    edge2 = bezier(tip, (tx+width*.4, ty+3), (mx+width, my+2), root, 12)
    poly(edge1 + edge2, color)
    line(bezier(root, (mx, my+2), (mx, my-3), tip, 12), vein, .45)


# Surface ripples and tiny suspended particles.
for i in range(21):
    x = rng.uniform(0, 165)
    y = rng.uniform(21, 33)
    length = rng.uniform(5, 20)
    line(bezier((x,y),(x+length*.3,y-1.5),(x+length*.7,y+1),(x+length,y-.3),12),
         rng.choice(((92,208,202),(64,184,191),(114,218,209))), .55)
for i in range(105):
    x, y = rng.uniform(4,172), rng.uniform(34,174)
    r = rng.choice((.25,.35,.55,.8))
    ellipse((x-r,y-r,x+r,y+r), rng.choice(((56,127,151),(63,147,162),(84,160,170))))

# Distant rocks and seabed outcrops.
for x, y, w, h, col in ((-8,181,47,33,(14,65,86)),(27,185,33,19,(16,71,91)),
                        (116,181,52,28,(13,60,82)),(152,182,35,40,(16,68,88))):
    poly([(x,y),(x+w*.08,y-h*.47),(x+w*.28,y-h*.88),(x+w*.49,y-h),
          (x+w*.72,y-h*.66),(x+w*.93,y-h*.40),(x+w,y)], col)
    line([(x+w*.10,y-h*.48),(x+w*.29,y-h*.86),(x+w*.49,y-h*.95),
          (x+w*.65,y-h*.67)], (30,88,103), .9)


def plant(x, y, height, lean, colors):
    dark, mid, light = colors
    stem = bezier((x,y),(x+lean*.6,y-height*.28),(x-lean*.3,y-height*.72),(x+lean,y-height))
    line(stem, dark, 2.0)
    line(stem, mid, .8)
    for k in range(2, 9):
        t = k / 10
        px, py = stem[round(t*(len(stem)-1))]
        side = -1 if k % 2 else 1
        reach = (1-t)*height*.22 + 3
        leaf((px,py),(px+side*reach,py-height*.19),(side*2),reach*.48,mid,light)
    leaf(stem[-5], stem[-1], lean*.15, 3.5, mid, light)


greens = [((9,62,68),(17,111,93),(63,151,109)),
          ((14,72,75),(28,130,100),(81,167,112)),
          ((17,76,82),(22,107,103),(52,145,120))]
for args in ((7,184,84,12,greens[0]),(23,185,104,-8,greens[1]),
             (35,186,71,10,greens[0]),(3,187,60,7,greens[1]),
             (54,183,43,-7,greens[2]),(169,183,93,-12,greens[0]),
             (158,185,65,7,greens[1])):
    plant(*args)

# Foreground stones with shaded facets.
for x,y,rx,ry in ((11,187,12,5),(30,191,9,4),(48,187,8,4),(65,193,7,3),
                   (120,190,10,4),(142,187,14,6),(163,192,10,4)):
    ellipse((x-rx-2,y+ry-2,x+rx+3,y+ry+2),(65,68,68))
    ellipse((x-rx,y-ry,x+rx,y+ry),(55,79,90))
    ellipse((x-rx+2,y-ry+1,x+rx-2,y+ry-2),(77,103,111))
    line([(x-rx+3,y-ry+2),(x-1,y-ry+1),(x+rx*.5,y-ry+2)],(105,127,128),.8)

# Branching coral at the right of the sand bed.
def coral(a, angle, length, depth):
    if depth == 0 or length < 2:
        return
    b = (a[0]+math.cos(angle)*length, a[1]+math.sin(angle)*length)
    line([a,b],(115,64,83),depth*1.15+1)
    line([(a[0]-.5,a[1]-.5),(b[0]-.5,b[1]-.5)],(220,116,111),depth*.85)
    ellipse((b[0]-1.2,b[1]-1.2,b[0]+1.2,b[1]+1.2),(255,172,132))
    coral(b,angle-.55,length*.70,depth-1)
    coral(b,angle+.56,length*.67,depth-1)

for x, angle, length in ((140,-1.8,10),(149,-1.35,11),(155,-1.05,8)):
    coral((x,183),angle,length,3)

for i in range(165):
    x = rng.uniform(2,174)
    y = rng.uniform(178,201)
    if y > sand_y(x) + 1:
        r = rng.uniform(.25,.8)
        ellipse((x-r,y-r*.55,x+r,y+r*.55),rng.choice(((190,166,118),(92,86,77),(149,127,96))))

# Small shells on the sand, with a shaded edge and radial ribs.
def shell(x, y, size):
    ellipse((x-size,y-size*.28,x+size,y+size*.45),(79,72,67))
    ellipse((x-size*.9,y-size*.65,x+size*.9,y+size*.25),(193,152,117))
    ellipse((x-size*.75,y-size*.62,x+size*.65,y+size*.06),(225,184,141))
    for k in range(-2,3):
        line([(x,y+size*.18),(x+k*size*.27,y-size*.48+abs(k)*size*.07)],
             (154,111,94),.45)

shell(79, 194, 4.5)
shell(101, 190, 3.5)
shell(112, 198, 2.7)

# Header and footer frame.
poly([(0,0),(175,0),(175,18),(0,18)],(7,30,49))
line([(0,18),(175,18)],(40,160,171),.8)
poly([(0,203),(175,203),(175,219),(0,219)],(7,30,49))
line([(0,203),(175,203)],(35,128,147),.7)
line([(1,19),(1,202)],(23,99,121),.65)
line([(174,19),(174,202)],(23,99,121),.65)

font_path = Path("C:/Windows/Fonts/consola.ttf")
def font(size):
    return ImageFont.truetype(str(font_path), size*S) if font_path.exists() else ImageFont.load_default(size=size*S)

def text(x,y,s,size,color):
    d.text((round(x*S),round(y*S)),s,font=font(size),fill=color,stroke_width=0)

ellipse((6,6,11,11),(72,220,190))
text(16,2,"AQUARIUM",10,(215,245,238))
text(146,3,"LIVE",8,(100,216,204))
text(8,204,"FEED",8,(147,208,208))
text(115,204,"FISH",8,(96,161,177))
background = quantize(im.resize((W,H),Image.Resampling.LANCZOS))

# Fish share their indexed artwork with the phone thumbnails.
from fish_art import NAMES, REGIONS, FISH_REGIONS, make_sprites, make_palettes
sprites = make_sprites()
palettes = make_palettes()



def c_array(name, values, ctype, cols=16):
    lines = [", ".join(str(v) for v in values[i:i+cols]) for i in range(0,len(values),cols)]
    return f"static const {ctype} {name}[] = {{\n  " + ",\n  ".join(lines) + "\n};\n"

def sea_scene(region=0):
    sea = background.copy()
    p = sea.load()
    for y in range(20, 202):
        for x in range(2, 174):
            if y < 49:
                skies = (((74,153,201),(255,205,143)), ((70,135,153),(167,204,176)),
                         ((44,94,163),(142,198,232)))
                color = mix(*skies[region], (y-20)/29)
            else:
                depth = (y-49)/153
                swell = math.sin(y*.48 + math.sin(x*.065)*1.8)
                waters = (((62,167,183),(12,70,109),(107,201,207)),
                          ((57,139,128),(15,63,67),(121,186,148)),
                          ((34,124,186),(8,40,99),(86,171,218)))
                top, bottom, glint = waters[region]
                color = mix(top, bottom, depth**.8)
                color = mix(color, glint, max(0, swell)*.20)
                if region == 0:
                    reflection = max(0, 1-abs(x-132)/(5+depth*32))
                    color = mix(color, (255,210,140), reflection*max(0,swell)*.32)
            p[x,y] = color
    dsea = ImageDraw.Draw(sea)
    if region == 0:
        dsea.ellipse((124,25,136,37), fill=(255,224,158))
        dsea.polygon([(2,47),(13,43),(23,44),(38,37),(53,43),(65,46),(79,48),(2,49)],
                     fill=(46,103,131))
    elif region == 1:
        dsea.polygon([(2,48),(15,38),(28,41),(39,45),(62,49),(2,49)], fill=(43,83,78))
        for x in (8, 19, 34, 147, 160, 170):
            points = [(x+int(5*math.sin(t*.10+x)), 194-t) for t in range(0,132,3)]
            dsea.line(points, fill=(99,119,64), width=2)
            for px, py in points[3::4]:
                dsea.polygon([(px,py),(px-5,py-5),(px-3,py-8),(px+1,py-3)], fill=(104,139,76))
                dsea.polygon([(px,py),(px+5,py-5),(px+4,py-8),(px-1,py-3)], fill=(126,151,83))
    dsea.line([(2,49),(173,49)], fill=(161,225,211))
    waves = random.Random(214)
    for y in range(53, 200, 4):
        depth = (y-49)/153
        x = waves.randint(2, 17)
        while x < 172:
            length = waves.randint(3, 8) + int(depth*10)
            points = [(min(173,x+n), y+int(round(math.sin(n/length*math.pi)* (1+depth))))
                      for n in range(length+1)]
            shade = mix((108,190,194),(25,91,125),depth)
            if abs(x-132) < 7+depth*25 and waves.random() < .65:
                shade = mix(shade,(255,211,148),.55)
            dsea.line(points, fill=shade)
            x += length + waves.randint(8, 20)
    dsea.rectangle((2,0,173,17), fill=(7,30,49))
    dsea.rectangle((2,204,173,219), fill=(7,30,49))
    small = ImageFont.load_default(size=10)
    dsea.text((8,2), ("CORAL REEF", "KELP FOREST", "OPEN OCEAN")[region],
              font=small, fill=(195,237,231))
    dsea.text((146,3), "LIVE", font=ImageFont.load_default(size=8), fill=(100,216,204))
    dsea.text((8,206), "SEA", font=ImageFont.load_default(size=8), fill=(147,208,208))
    dsea.text((115,206), "FISH", font=ImageFont.load_default(size=8), fill=(96,161,177))
    return quantize(sea)

sea_backgrounds = [sea_scene(i) for i in range(3)]
sea_background = sea_backgrounds[0]

header = "#pragma once\n#include <stdint.h>\n// Generated by art/generate_scene.py\n"
header += c_array("SCENE_BACKGROUND",[rgb565(c) for c in background.getdata()],"uint16_t")
header += c_array("SEA_BACKGROUND",[rgb565(c) for c in sea_background.getdata()],"uint16_t")
for i in (1, 2):
    header += c_array(f"SEA_BACKGROUND_{i}",[rgb565(c) for c in sea_backgrounds[i].getdata()],"uint16_t")
header += c_array("SINE_TABLE",[round(32767*math.sin(2*math.pi*i/256)) for i in range(256)],"int16_t")
for kind, frames in sprites.items():
    header += f"constexpr int {kind.upper()}_W = {frames[0].width}, {kind.upper()}_H = {frames[0].height};\n"
    for i, frame in enumerate(frames):
        header += c_array(f"{kind.upper()}_{i}",list(frame.getdata()),"uint8_t",32)
header += "static const uint16_t FISH_PALETTES[][7] = {\n"
header += ",\n".join("  {"+", ".join(str(rgb565(c)) for c in row)+"}" for row in palettes) + "\n};\n"
(ROOT / "scene_assets.h").write_text(header,encoding="utf-8")
import json
thumbs = ROOT / "server" / "fish"
thumbs.mkdir(exist_ok=True)
sheet = Image.new("RGB", (4*150, math.ceil(len(NAMES)/4)*105), (15, 45, 59))
sd = ImageDraw.Draw(sheet)
for i, name in enumerate(NAMES):
    frame = sprites[f"fish_{i}"][1]
    rgba = Image.new("RGBA", frame.size)
    rgba.putdata([(*palettes[i][v],255) if v else (0,0,0,0) for v in frame.getdata()])
    rgba.save(thumbs / f"{i}.png")
    art = rgba.resize((frame.width*3,frame.height*3), Image.Resampling.NEAREST)
    x, y = (i%4)*150, (i//4)*105
    sheet.paste(art, (x+(150-art.width)//2,y+(85-art.height)//2), art)
    sd.text((x+8,y+88), f"{i+1:02}", fill=(174,225,218))
sheet.save(ROOT / "art" / "fish-catalog.png")
catalog = {"regions": REGIONS, "fish": [{"name": name, "region": FISH_REGIONS[i]}
                                       for i, name in enumerate(NAMES)]}
(ROOT / "server" / "fish-catalog.json").write_text(json.dumps(catalog, ensure_ascii=False), encoding="utf-8")
(ROOT / "server" / "fish-catalog.js").write_text(
    "const fishCatalog = " + json.dumps(catalog, ensure_ascii=False) + ";\n", encoding="utf-8")
for i, sea in enumerate(sea_backgrounds):
    sea.resize((352,440), Image.Resampling.NEAREST).save(ROOT / "art" / f"sea-region-{i}.png")

# Preview uses the same positions and palette indices as the sketch.
def smooth(x):
    x = max(0, min(1, x))
    return x*x*(3-2*x)


def attraction(age, fed):
    if not fed or age >= 4400:
        return 0
    if age < 800:
        return smooth(age/800)
    if age < 2800:
        return 1
    return 1-smooth((age-2800)/1600)


def food_y(age):
    return 30+min(age,2800)*.024


def pose(kind, i, t, age, fed, speed, start, lane, amp, phase):
    w,h = sprites[kind][0].size
    travel = W-w-10
    angle = t*(speed+i*2.1)*2/travel+start+i*1.37
    cx = 5+(math.sin(angle)+1)*.5*travel+w*.5
    cy = (34,69,104,139)[i]+3.5*math.sin(t*1.65+phase+i*1.2)+h*.5
    a = attraction(age,fed)
    tx = (66,111,66,110)[i]+2*math.sin(age*.003)
    ty = food_y(age)+(0,28,21,1)[i]
    return cx+(tx-cx)*a, cy+(ty-cy)*a, a, math.cos(angle)>=0


def hook_y(age):
    return 24 + int(70 * (smooth(age / 900) - smooth((age - 2600) / 2200)))


def preview(t, feed_age=None, fishing_age=None, target=0, mask=15):
    canvas = background.copy()
    draw = ImageDraw.Draw(canvas)
    for i in range(14):
        y = 174 - ((t * (11+i%5*2) + i*17) % 144)
        x = 15 + (i*37 % 148) + 2*math.sin(t*1.8+i)
        r = 1 + (i%3 == 0)
        draw.ellipse((x-r,y-r,x+r,y+r),outline=(89,174,188),width=1)
        draw.point((x-r+1,y-r),fill=(150,215,211))
    species = [(f"fish_{i}", i, 18 + (i*7)%13, 1.4+i*.43, 50, 4, i*.6)
               for i in range(len(NAMES))]
    slot = 0
    for species_id, (kind, p, speed, start, lane, amp, phase) in enumerate(species):
        if not mask & (1 << species_id) or slot >= 4:
            continue
        i = slot
        slot += 1
        f = sprites[kind][(0,1,2,1)[int(t*1000/85)%4]]
        age = feed_age if feed_age is not None else 0
        args = (speed,start,lane,amp,phase)
        cx,cy,a,right = pose(kind,i,t,age,feed_age is not None,*args)
        previous = pose(kind,i,t-.02,max(0,age-20),feed_age is not None,*args)
        if fishing_age is not None and species_id == target:
            a = smooth((fishing_age - 500) / 1900)
            cx += (90 - f.width * .45 - cx) * a
            cy += (hook_y(fishing_age) + 5 - cy) * a
            old_a = smooth((max(0, fishing_age - 20) - 500) / 1900)
            old_x = previous[0] + (90 - f.width * .45 - previous[0]) * old_a
            if a > .85:
                right = True
            elif abs(cx-old_x) > .05:
                right = cx > old_x
        elif a > .85:
            right = i in (0,2)
        elif abs(cx-previous[0]) > .05:
            right = cx > previous[0]
        x,y = int(cx-f.width*.5),int(cy-f.height*.5)
        rgba = Image.new("RGBA",f.size)
        rgba.putdata([(*rgb888(rgb565(palettes[p][v])),255) if v else (0,0,0,0) for v in f.getdata()])
        if not right:
            rgba = rgba.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
        canvas.paste(rgba,(x,y),rgba)
    if feed_age is not None and feed_age < 2800:
        for i in range(8-int(feed_age/400)):
            x = 74+(i*13 % 32)+int(3*math.sin(feed_age*.004+i))
            y = int(food_y(feed_age))-i*2
            draw.point((x,y), fill=rgb888(0xFDE4))
            draw.point((x+1,y), fill=rgb888(0xFDE4))
            draw.point((x,y+1), fill=rgb888(0xBCA3))
    if fishing_age is not None:
        y = hook_y(fishing_age)
        draw.line((90,20,90,y), fill=rgb888(0xC6BA))
        for dy in range(-3,4):
            for dx in range(-3,4):
                if dx*dx + dy*dy <= 9:
                    draw.point((90+dx,28+dy), fill=rgb888(0xF8C4 if dy < 0 else 0xFFE8))
        draw.line([(90,y+1),(90,y+2),(91,y+3),(92,y+3),(93,y+2),(93,y+1)], fill=rgb888(0xD6BA)
        )
    letters = "READYTINGW"
    glyphs = ((30,17,17,30,20,18,17),(31,16,16,30,16,16,31),(14,17,17,31,17,17,17),
              (30,17,17,17,17,17,30),(17,17,10,4,4,4,4),(31,4,4,4,4,4,4),
              (14,4,4,4,4,4,14),(17,25,21,19,17,17,17),(14,17,16,23,17,17,14),
              (17,17,17,21,21,21,10))
    status = "EATING" if feed_age is not None and feed_age < 4400 else (
        "WAIT" if feed_age is not None and feed_age < 10000 else "READY")
    color = rgb888(0xFDE4 if status == "EATING" else 0x75DE if status == "WAIT" else 0xB7F2)
    for n, letter in enumerate(status):
        for row, bits in enumerate(glyphs[letters.index(letter)]):
            for col in range(5):
                if bits & (1 << (4-col)):
                    x, y = 40+n*12+col*2, 206+row*2
                    draw.rectangle((x,y,x+1,y+1), fill=color)
    count = sum(bool(mask & (1 << i)) for i in range(len(NAMES)))
    for row, bits in enumerate(((14,17,19,21,25,17,14),(4,12,4,4,4,4,14),
                                (14,17,1,2,4,8,31),(30,1,1,14,1,1,30),
                                (2,6,10,18,31,2,2))[count]):
        for col in range(5):
            if bits & (1 << (4-col)):
                x, y = 146+col*2, 206+row*2
                draw.rectangle((x,y,x+1,y+1), fill=rgb888(0xB7F2))
    return canvas

preview(2).resize((528,660),Image.Resampling.NEAREST).save(ROOT / "art" / "preview.png")
frames = [preview(i*.12).resize((352,440),Image.Resampling.NEAREST) for i in range(80)]
frames[0].save(ROOT / "art" / "aquarium-preview.gif",save_all=True,append_images=frames[1:],
               duration=120,loop=0,optimize=True)
feeding = [preview(1+i*.12, feed_age=int(i*.12*1000)).resize((352,440),Image.Resampling.NEAREST)
           for i in range(41)]
feeding[0].save(ROOT / "art" / "feeding-preview.gif",save_all=True,append_images=feeding[1:],
                duration=120,loop=0,optimize=True)
feeding[10].save(ROOT / "art" / "feeding-preview.png")
def sea_preview(t, phase, age, qte_round=0, challenge=0):
    sea = sea_background.copy()
    lift = smooth(age/1800) if phase == 5 else 0
    bx, by = 90+int(28*lift), 130-int(58*lift)
    if phase == 3:
        bx += int(7*math.sin(age*.009))
    d = ImageDraw.Draw(sea)
    if phase == 2:
        for ring in range(3):
            progress = (age/850 + ring/3) % 1
            rx, ry = 7+int(36*progress), 2+int(11*progress)
            d.ellipse((90-rx,131-ry,90+rx,131+ry),outline=rgb888(0xD7FF if progress < .65 else 0x75DE))
    d.line([(12+int((bx-12)*n/120),201+int((by-201)*n/120+5*math.sin(n/120*math.pi)))
            for n in range(121)],fill=rgb888(0x65B9))
    if phase == 5:
        f = sprites["fish_3"][(0,1,2,1)[int(t*1000/85)%4]]
        rgba = Image.new("RGBA", f.size)
        rgba.putdata([(*rgb888(rgb565(palettes[3][v])),255) if v else (0,0,0,0) for v in f.getdata()])
        sea.paste(rgba,(int(bx-12-f.width*.5),int(by+10-f.height*.5)),rgba)
    bob = by + (int(3*math.sin(age*.018)) if phase == 2 else int(math.sin(age*.005)))
    d.ellipse((bx-3,bob-5,bx+3,bob+4),fill=rgb888(0xFFE8))
    d.pieslice((bx-3,bob-5,bx+3,bob+4),180,360,fill=rgb888(0xF8C4))
    d.rectangle((140,1,173,16),fill=(8,28,49))
    pull_label = "HOLD" if challenge == 1 else "TAPS" if challenge == 3 else "PULL"
    d.text((145,4),{1:"WAIT",2:"BITE",3:pull_label,5:"REEL"}[phase],font=ImageFont.load_default(size=8),
           fill=(255,224,0) if phase == 2 else (125,235,220))
    if phase == 3:
        d.rectangle((12,174,163,197),fill=rgb888(0x1089))
        d.rectangle((16,182,159,190),fill=rgb888(0x296B))
        if challenge == 3:
            taps = min(4, age//240)
            for i in range(taps):
                d.rectangle((16+i*36,182,49+i*36,190),fill=rgb888(0x47E9))
        else:
            if challenge == 1:
                d.rectangle((16+900*143//2200,182,16+1700*143//2200,190),fill=rgb888(0x36C9))
                pos = min(1000, age*1000//2200)
            else:
                index = {0:0, 2:1, 4:2}[challenge]
                low, high, period = (340,180,560)[index], (660,470,810)[index], (2400,2100,1800)[index]
                d.rectangle((16+low*143//1000,182,16+high*143//1000,190),fill=rgb888(0x36C9))
                p = age % period
                pos = (p if p*2 <= period else period-p)*2000//period
            x = 16+pos*143//1000
            d.rectangle((x-1,179,x+1,194),fill=rgb888(0xFFE0))
        for i in range(3):
            d.rectangle((16+i*9,175,21+i*9,177),fill=rgb888(0x47E9 if i < qte_round else 0x3A8E))
    reveal = smooth(age/450) if phase == 1 else 1
    if phase == 5:
        reveal *= 1-smooth((age-1750)/450)
    edge = int(W*reveal)
    tank = preview(t)
    tank.paste(sea.crop((0,0,edge,H)),(0,0))
    return tank

phases = ([(1,i*120,0,0) for i in range(22)] + [(2,i*120,0,0) for i in range(12)]
          + [(3,i*120,r,c) for r,c in enumerate((3,0,1)) for i in range(14)]
          + [(5,i*120,0,0) for i in range(19)])
fishing = [sea_preview(1+i*.12,phase,age,rnd,challenge).resize((352,440),Image.Resampling.NEAREST)
           for i,(phase,age,rnd,challenge) in enumerate(phases)]
fishing[0].save(ROOT / "art" / "fishing-preview.gif",save_all=True,append_images=fishing[1:],
                duration=120,loop=0,optimize=True)
