"""Build the Leuchtfehde artwork and cues with Pillow + NumPy."""
from math import sin, cos, pi
from pathlib import Path
from struct import pack
import wave
import numpy as np
from PIL import Image, ImageDraw

out = Path(__file__).resolve().parents[1] / 'assets'
out.mkdir(exist_ok=True)
records = {}


def sprite(key, image):
    w, h = image.size
    records[65536+key] = 2, pack('<II', w, h) + image.convert('RGBA').tobytes()
    records[196608+key] = 3, pack('<I4f7f', 65536+key, 0, 0, w, h, .5, .5, 100, 0, 0, 0, 0)


def sky(key, seed, tint):
    rng = np.random.default_rng(seed)
    y, x = np.mgrid[-1:1:1024j, -1:1:768j].astype('f')
    u = x*cos(seed) + y*sin(seed)
    v = y*cos(seed) - x*sin(seed)
    haze = np.zeros_like(x)
    for i in range(4):
        field = rng.normal(size=(6 << i, 5 << i)).astype('f')
        haze += np.asarray(Image.fromarray(field).resize((768, 1024), Image.Resampling.BICUBIC)) / (2**i)
    ribbon = v + .26*np.sin(3*u+seed) + .09*haze
    light = .23 + .28*np.exp(-1.6*(x*x+y*y)) + .29*np.exp(-4*ribbon**2)
    light += .12*haze + .11*np.exp(-42*(ribbon-.28)**2)
    rgb = np.array([8, 6, 27]) + light[..., None]*tint
    rgb += np.exp(-3*((u+.68)**2+(v+.32)**2))[..., None]*[2, 24, 35]
    sky = Image.fromarray(rgb.clip(0,255).astype('uint8'))
    d = ImageDraw.Draw(sky, 'RGBA')
    for _ in range(950):
        a,b = rng.integers([768,1024]).tolist()
        r = rng.choice([0,0,0,1,1,2,3])
        if r:
            d.ellipse((a-r,b-r,a+r,b+r), fill=(176,203,255,48//r))
        d.point((a,b), fill=(228,240,255,int(rng.integers(30,145))))
    sprite(key, sky)


for i, (key, tint) in enumerate(zip([164,195,148,165,214,167,185,163],
        [(54,22,96),(35,40,103),(88,16,75),(12,61,91),
         (76,28,112),(28,54,78),(83,32,63),(35,24,90)])):
    sky(key, i+1, tint)


def mask(key, alpha):
    a = Image.fromarray((255*alpha.clip(0,1)).astype('uint8'))
    image = Image.new('RGBA', a.size, 'white')
    image.putalpha(a)
    sprite(key, image)


y,x = np.mgrid[:53,:53]
mask(216, 26.55-np.hypot(x-26,y-26))
y,x = np.mgrid[:61,:53]
mask(196, y-3.5-2.8*np.sin(x*.119)-.6*np.sin(x*.238))
y,x = np.mgrid[-1:1:192j,-1:1:192j]
r = np.hypot(x,y)
mask(155, np.exp(-4*r*r)*(1-r**6))
mask(171, np.exp(-6*r*r) + .23*np.exp(-55*(r-.46)**2))
mask(160, (1.01-r)*86 * np.clip((r-.865)*84,0,1) * np.clip(1.1-.19*y,0,1))
mask(205, np.clip(2.4-abs(r-.9)*85,0,1)*(np.cos(8*np.arctan2(y,x))>-.67))


def icon(key, paint, size=(128,128)):
    a = Image.new('L', (512,512))
    paint(ImageDraw.Draw(a))
    image = Image.new('RGBA',size,'white')
    image.putalpha(a.resize(size,Image.Resampling.LANCZOS))
    sprite(key,image)


def hand(d):
    d.rounded_rectangle((130,205,440,440),76,255)
    for i in range(4):
        x = 130+i*77
        d.rounded_rectangle((x, [4,136,161,190][i],x+79,326),39,255)
        if i:
            d.line((x,100,x,231),0,9)
    d.line((66,254,195,395),255,85)
    d.ellipse((24,212,108,296),255)
    d.rounded_rectangle((186,373,389,507),36,255)


def retry(d):
    d.arc((53,53,459,459),-90,209,255,65)
    d.polygon([(0,157),(155,182),(112,24)],255)


def drop(d):
    d.ellipse((7,130,505,508),255)
    d.polygon([(7,311),(256,0),(505,311)],255)


icon(178, hand)
icon(177, retry)
icon(211, drop, (88,116))
icon(182, lambda d:d.line([(395,34),(139,256),(395,478)],255,99,'curve'))
icon(192, lambda d:d.rounded_rectangle((3,4,508,507),120,255),(256,116))
for key in (172,184):
    icon(key,lambda d:d.rounded_rectangle((8,149,503,362),110,255))
for i,(frame,mark) in enumerate(zip([142,179,198,181],[215,144,202,190])):
    def emblem(d):
        if i==0:
            d.polygon([(295,86),(122,284),(231,284),(204,428),(393,211),(279,211)],255)
        elif i==1:
            for a in (106,251):
                d.line([(a,133),(a+114,256),(a,379)],255,54,'curve')
        elif i==2:
            d.polygon([(256,95),(393,144),(372,306),(256,413),(140,306),(119,144)],255)
            d.polygon([(256,152),(337,180),(321,281),(256,343)],0)
        else:
            d.ellipse((144,144,368,368),outline=255,width=36)
            d.ellipse((212,212,300,300),255)
            for k in range(4):
                a=k*pi/2
                d.line([(256+j*cos(a),256+j*sin(a)) for j in (92,174)],255,35)
    icon(mark,emblem)
    icon(frame,lambda d:d.ellipse((8,8,503,503),outline=255,width=32))


def cue(name, tones, decay):
    t = np.arange(int(48000*(tones[-1][0]+decay*7)))/48000
    mix = np.zeros_like(t)
    for start, f, bend in tones:
        u = np.maximum(0,t-start)
        phase = 2*pi*(f*u+bend*.045*(1-np.exp(-u/.045)))
        env = (1-np.exp(-u/.002))*np.exp(-u/decay)
        mix += env*(np.sin(phase)+.19*np.sin(2.007*phase)*np.exp(-u/.06))
    with wave.open(str(out/(name+'.wav')),'wb') as wav:
        wav.setparams((1,2,48000,0,'NONE',''))
        wav.writeframes((mix*15000/np.max(abs(mix))).astype('<i2').tobytes())


cue('click',[(0,824,330)],.016)
cue('gain',[(0,587,-275),(.065,880,-80)],.064)
cue('loss',[(0,330,260),(.075,220,130)],.081)
cue('victory',[(0,440,-60),(.095,659,-55),(.19,880,-40),(.31,1175,-30),(.31,587,0)],.23)
cue('defeat',[(0,392,45),(.16,311,25),(.35,196,40),(.355,147,10)],.24)



def stage(n):
    rng = np.random.default_rng(907*n)
    if n == 1:
        points = [(1.38,.22),(-1.38,-.22)]
        owners = {1:1,0:2}
    elif n == 2:
        points = [(-1.12,-1.62),(.56,-.1),(-.38,1.98)]
        owners = {0:1,2:2}
    else:
        cols = min(5,2+n//10)
        rows = 2+(n//3)%3+n//19
        points = [((a-(cols-1)/2)*1.95+.38*(b%2)+rng.uniform(-.16,.16),
                   (b-(rows-1)/2)*1.86+rng.uniform(-.14,.14))
                  for b in range(rows) for a in range(cols)]
        owners = {0:1,len(points)-1:2}
        if n>=14 and n%3:
            owners[cols-1]=3
        if n>=28 and n%3==2:
            owners[len(points)-cols]=4
    links = [set() for _ in points]

    def connect(a,b):
        links[a].add(b)
        links[b].add(a)

    if n<3:
        for i in range(len(points)-1):
            connect(i,i+1)
    else:
        for i in range(len(points)):
            if i>=cols:
                connect(i,i-cols)
            if i%cols:
                if i<cols or rng.random()<.78:
                    connect(i,i-1)
                if i>=cols and rng.random()<.58:
                    connect(i-cols,i-1) if (i//cols)%2 else connect(i-cols-1,i)
    extra = {}
    if n>=3:
        for i,owner in owners.items():
            free = links[i]-owners.keys()-extra.keys()
            if free:
                extra[min(free)]=owner
        if len(extra)!=len(owners):
            extra.clear()
    nodes, edges = bytearray(), []
    for i,(x,y) in enumerate(points):
        player = owners.get(i,0)
        units = (7 if player==1 else 1) if n<=2 else (4 if player else rng.integers(1,5))
        bonus = 1+(i+n)%4 if not player and n>=4 and (i+n)%3==0 else 0
        nodes.extend(pack('<Iff6I',i+1,x,y,units,player,0,bonus,len(edges),len(links[i])))
        edges.extend(sorted(j+1 for j in links[i]))
    header = pack('<II4f4I',n,min(4,n//10),0,0,-10,5,len(points),len(edges),len(extra),bool(extra))
    records[n] = 1, header+nodes+pack('<%dI'%len(edges),*edges)+b''.join(
        pack('<II',i+1,p) for i,p in extra.items())


for level in range(1,51):
    stage(level)

with (out/'leuchtfehde.lfa').open('wb') as f:
    f.write(pack('<4sI',b'LFA1',len(records)))
    for key,(kind,data) in sorted(records.items()):
        f.write(pack('<4I',key,kind,0,len(data)))
        f.write(data)
