# Charted numbers, titles, quotes and literature over the stills, and the storyboard sheet. The sheet is not built while must_have.py finds a gap.
import json,os,sys
from PIL import Image,ImageDraw,ImageFont,ImageOps
from style import C,FONT,PLACE,CONF
from must_have import check
f=lambda z,w='Bold':ImageFont.truetype(FONT.format(w),z)
SW='Smith & Wessel 1990'; FC='Fritsch & Carlson 1980'; DE='Dean 1991'; MT='Munk & Traylor 1947'; ME='Merwade, Maidment & Goff 2006'; JW='Jacobson, Weinkauf & Sorkine 2012'; PR='Prasad 2007'; FP='Favalli & Pareschi 2004'
OWN={'f0','head','p8','wat','f5b','f6'}  # stills that carry their own marks and numbers (port.py, notes.py)
CARD=[ # id, place (None: a section, it carries its own numbers), title, line, quote, literature, covers
 ('f0','cooper','The chart says no','A loaded ship leaves the port. By the chart its way to the sea is cut twice.',None,None,'SHIP PORT STORY'),
 ('k1','cooper','What the chart knows','Gold is charted: a few contours, a few soundings. Nothing in between.',None,None,'G1 STORY'),
 ('lead','cooper','Leadline','A new layer for your chart, built by the laws of the seabed.',None,None,'PRODUCT DATA G1 STORY'),
 ('f2a','favorite','One band closes a strait','Favorite Channel, Alaska. One depth area: 18 to 300 ft.','“conservative shallow-water portrayal in otherwise navigable waters”   Capt. R. Sharma',None,'PB2 SHIP STORY'),
 ('f2b','favorite','Its own soundings open it','Same chart. The track of a real cruise ship, July 2019.',None,None,'PB2 SHIP STORY'),
 ('el','','Where does the seabed run?','Same four depths. Flat triangles fold; an elastic sheet bends.','“the mariner has to draw more or less 50 NM of lines”   E. Caroletti',SW,'PB3 S1 G1 STORY'),
 ('p1',None,'No false trough','Lituya Bay, Alaska. The bottom keeps going down.',None,FC,'P1 STORY'),
 ('l6',None,'No invented pit','No charted depth, no hollow.',None,JW,'L6'),
 ('p2',None,'Steep near the shore, gentle offshore','The bottom levels off: 29 ft deeper than straight lines.',None,DE,'P2'),
 ('head','lituya','Steep off a headland, gentle in a bay','The same distance from the shore.',None,MT,'P3'),
 ('p8','lituya','Smooth along the shore, not across it','A loop between the soundings that nobody measured. The rule removes it.',None,ME,'P8'),
 ('bay','lituya','The landforms','Lituya Bay: the deep axis, a bank, a pit.',None,FP,'L1 L5 P5'),
 ('wat','lituya','Drop the water 120 ft','The new shoreline is the 120 ft contour.',None,None,'S4 STORY'),
 ('f3a','lmoeenaive','A channel cut off by flat triangles','Louisiana coast. Triangles join bank to bank.',None,None,'P6 STORY'),
 ('f3b','lmoee','A channel keeps its bed','Same chart, same soundings.',None,PR,'P6'),
 ('cut',None,'The same channel, cut across','Flat triangles lose 7 ft of depth.',None,PR,'P6'),
 ('met','',None,None,None,None,'METHODS NOAI STORY'),
 ('f1','cooper','Back at the bend','White is computed: a contour every 3 ft. Red is what stays too shallow.','“you cannot keep 15 m contour everything will be blue”   Second officer, LNG tanker',None,'PB1 G1 STORY'),
 ('f4','cooper','What is measured, what is guessed','Green on the charted data. It fades with distance from it.','“you should not rely on these chartered depths”   Master, product tanker',None,'PB4 C1 STORY'),
 ('f5b','cooper','Out of the port by hand','The officer hops from depth to depth.','“I am always working outside of what it defines as the safe waters especially in tidal ports”   Chief officer, cruise ship',None,'PORT PB3 PB5 STORY'),
 ('f5',None,'The same ship, the same tide','By the chart it is aground. By the seabed it floats.',None,None,'PB5 C3 STORY'),
 ('f6','cooper','The way out of the port',None,None,None,'FINE SHIP PORT GO STORY'),
 ('open',None,'It opens on top of your chart','NOAA chart and the leadline layer in OpenCPN. Exports in S-57 and S-101.',None,None,'LAYER DATA PRODUCT STORY'),
 ('get','cooper','What the layer gives you',None,None,None,'PRODUCT DATA FINE C1 STORY'),
 ('cr','','Sources',None,None,None,'CRED STORY')]
CREDITS=[('Charts','NOAA ENC US5SC1LO, US5SC1MO, US4AK5RJ, US5LMOEE, US5AK1NB'),('Tide','NOAA CO-OPS predictions, station 8664022'),('Ship tracks','AIS, MarineCadastre, NOAA Office for Coastal Management'),('Land','USGS 3D Elevation Program'),
 ('Elastic sheet','Smith & Wessel, Geophysics 55, 1990'),('No false trough','Fritsch & Carlson, SIAM J. Numer. Anal. 17, 1980'),('Shore profile','Dean, J. Coastal Research 7, 1991'),('Headland and bay','Munk & Traylor, J. Geology 55, 1947'),('Along the shore','Merwade, Maidment & Goff, J. Hydrology 331, 2006'),('Channel bed','Prasad, Image and Vision Computing 25, 2007'),('Deep axis','Favalli & Pareschi, J. Geophysical Research 109, 2004'),('No invented pit','Jacobson, Weinkauf & Sorkine, Computer Graphics Forum 31, 2012')]
W,H=1920,1080; hx=lambda h:tuple(int(h[i:i+2],16) for i in(1,3,5))
def pill(d,x,y,t,c,ink): w=d.textlength(t,font=f(30)); d.rounded_rectangle((x,y,x+w+44,y+50),25,fill=c); d.text((x+22,y+6),t,font=f(30),fill=ink); return w+44
def shade(im,y0,y1,a):  # a soft dark edge under the words
    m=Image.new('L',(1,H)); [m.putpixel((0,y),int(255*a*max(0,min(1,(y1-y)/(y1-y0))))) for y in range(H)]; im.paste(Image.new('RGB',(W,H),C['shade']),(0,0),m.resize((W,H)))
def numbers(d,i,p,metadata=None):
    J=json.load(open(f'sb/{i}.json')) if metadata is None else metadata
    used=[(x,y) for x,y,_ in J['mark'].values()]; gap=PLACE[p]['label']; bottom=H-110
    free=lambda x,y,g:170<y<bottom and 50<x<W-50 and all(abs(x-u)>g*1.5 or abs(y-v)>g*.8 for u,v in used)
    lev={}
    for x,y,z in J['labels']: lev.setdefault(round(z),[]).append((x,y))
    for z,L in lev.items():
        n=0
        for x,y in L[len(L)//5:]+L[:len(L)//5]:
            if n<1 and free(x,y,110):
                t=f'{z} ft'; w=d.textlength(t,font=f(21)); d.rounded_rectangle((x-w/2-9,y-15,x+w/2+9,y+15),15,fill=C['shade']); d.text((x-w/2,y-13),t,font=f(21),fill=C['charted']); used.append((x,y)); n+=1
    S=sorted(J['soundings'],key=lambda s:s[2]); shown=0
    for x,y,z in S:
        if not(0<y<H): continue
        d.ellipse((x-6,y-6,x+6,y+6),fill=C['charted'],outline=C['ink'],width=2)
    for x,y,z in S:
        if free(x+16,y,gap): d.text((x+11,y-14),f'{z:.0f}',font=f(22),fill=C['label'],stroke_width=3,stroke_fill=C['ink']); used.append((x+16,y)); shown+=1
    if not J['soundings'] or not lev: sys.exit(f'{i}: no charted soundings or isobaths in the picture')
    print(i,'soundings',len(S),'numbers',shown,'isobaths',sorted(lev))
    return J['mark']

def bend_ring(draw,x,y):
    draw.ellipse((x-29,y-29,x+29,y+29),outline=C['shade'],width=9)
    draw.ellipse((x-27,y-27,x+27,y+27),outline=C['text'],width=5)

def confidence_scale(draw):
    for k in range(420):
        q=k/419
        a,b=next((u,v) for u,v in zip(CONF,CONF[1:]) if u[0]<=q<=v[0])
        t=(q-a[0])/(b[0]-a[0])
        color=tuple(round(m*(1-t)+n*t) for m,n in zip(hx(a[1]),hx(b[1])))
        draw.line([(1400+k,70),(1400+k,96)],fill=color)
    draw.text((1400,104),'guessed',font=f(28),fill=C['text'])
    draw.text((1820-draw.textlength('measured',font=f(28)),104),'measured',font=f(28),fill=C['text'])

def product_intro(title, line, plate):
    with Image.open('sb/k1.png') as chart, Image.open('sb/product-plan.png') as bed:
        im = chart.convert('RGB')
        im.paste(bed.crop((W//2, 0, W, H)), (W//2, 0))
    shade(im, 40, 260, .72)
    draw = ImageDraw.Draw(im, 'RGBA')
    draw.line((W//2, 205, W//2, H), fill=(*hx(C['text']), 115), width=2)
    draw = ImageDraw.Draw(im)
    marks = numbers(draw, 'k1', 'cooper')
    x, y, _ = marks['bend']
    bend_ring(draw,x,y)
    if not plate:
        draw.text((70, 29), title, font=f(84), fill=C['text'])
        draw.text((74, 132), line, font=f(39, 'Regular'), fill=C['text2'])
        pill(draw, 70, H-98, 'The chart you have', C['shade'], C['text'])
        pill(draw, W//2+44, H-98, 'The layer leadline adds', C['shade'], C['text'])
    return im


def product_summary(title):
    panels = (
        ('product-plan', 'Contours at the depth you need'),
        ('product-bed', 'The seabed between them'),
        ('f4', 'How far to trust each place'),
        ('f1', 'Where your ship has water, at your tide'),
    )
    im = Image.new('RGB', (W, H), C['table'])
    draw = ImageDraw.Draw(im)
    draw.text((70, 32), title, font=f(58), fill=C['text'])
    for index, (shot, caption) in enumerate(panels):
        with Image.open(f'sb/{shot}.png') as source:
            picture = source.convert('RGB')
        with open(f'sb/{shot}.json') as metadata:
            chart = json.load(metadata)
        if not chart['soundings'] or not chart['labels']:
            raise ValueError(f'{shot}: product view has no gold chart data')
        dots = ImageDraw.Draw(picture)
        for x, y, _ in chart['soundings']:
            dots.ellipse((x-5,y-5,x+5,y+5),fill=C['charted'],outline=C['ink'],width=2)
        left = 70 + (index % 2)*908
        top = 125 + (index // 2)*466
        tile = ImageOps.fit(picture, (872, 394), Image.Resampling.LANCZOS)
        im.paste(tile, (left, top))
        draw.text((left, top+408), caption, font=f(35), fill=C['text'])
    return im


def viewer_card(state,title,line):
    with Image.open(f'sb/open-{state}.png') as screenshot:
        if screenshot.width>W or screenshot.height>H-180:
            raise ValueError("The native chart window must fit below the title")
        image = Image.new('RGB',(W,H),C['table'])
        image.paste(screenshot,((W-screenshot.width)//2,H-screenshot.height))
    if title:
        draw = ImageDraw.Draw(image)
        draw.text((70,36),title,font=f(54),fill=C['text'])
        draw.text((72,108),line,font=f(33,'Regular'),fill=C['text2'])
    return image


def one(i,p,title,line,quote,lit,cov,*,plate=False):
    folder='plates' if plate else 'out'
    if i == 'lead':
        product_intro(title, line, plate).save(f'{folder}/{i}.png')
        return
    if i == 'get':
        product_summary(title).save(f'{folder}/{i}.png')
        return
    if i == 'open':
        viewer_card('on', None if plate else title, line).save(f'{folder}/{i}.png')
        if not plate:
            viewer_card('off',title,line).save('out/open-off.png')
        return
    im=Image.open(f'sb/{"bay" if i=="cr" else i}.png').convert('RGB'); assert im.size==(W,H),i
    if i=='cr': im=Image.blend(im,Image.new('RGB',(W,H),C['shade']),.8)
    if i=='f5': sky=im.crop((0,0,W,1)).resize((W,110)); low=im.crop((0,0,W,H-110)); im.paste(low,(0,110)); im.paste(sky,(0,0))  # room for the title above the mast
    d=ImageDraw.Draw(im); mk=numbers(d,i,p) if p and i not in OWN else {}
    if not title:
        if plate and i=='met': im.paste(C['table'],(0,0,W,116))  # the methods title sits on a plain background
        im.save(f'{folder}/{i}.png'); return
    if p is not None and i!='cr': shade(im,*((20,130) if i=='f6' else (40,230)),.72); d=ImageDraw.Draw(im)
    if quote: im=im.transpose(Image.FLIP_TOP_BOTTOM); shade(im,30,170,.75); im=im.transpose(Image.FLIP_TOP_BOTTOM); d=ImageDraw.Draw(im)
    if not plate:
        d.text((70,40),title,font=f(54),fill=C['text']); line and d.text((72,112),line,font=f(33,'Regular'),fill=C['text2'])
        if quote: d.text((72,H-72),quote,font=f(31,'Italic'),fill=C['text'],stroke_width=0 if p is not None else 2,stroke_fill=C['ink'])
        if lit: w=d.textlength(lit,font=f(27)); d.rounded_rectangle((W-w-108,50,W-64,98),24,fill=C['shade']); d.text((W-w-86,57),lit,font=f(27),fill=C['text2'])
    for n,(x,y,z) in mk.items():
        if n=='bend': bend_ring(d,x,y)
        else: a,b=dict(bank=(90,-150),pit=(-130,-110))[n]; d.line([(x,y),(x+a,y+b)],fill=C['text'],width=4); w=d.textlength(n.title(),font=f(30))+44; pill(d,x+a-w/2,y+b-25,n.title(),C['text'],C['ink'])
    if i=='bay': pill(d,300,560,'Deep axis',C['axis'],C['ink'])
    if i=='el': pill(d,552,890,'Flat triangles',C['closed'],C['text']); pill(d,1400,890,'Elastic sheet',C['text'],C['ink'])
    if i=='f4':
        confidence_scale(d)
    if i=='cr':
        for k,(a,b) in enumerate(CREDITS): d.text((72,160+k*70),a,font=f(34),fill=C['charted']); d.text((430,160+k*70),b,font=f(34,'Regular'),fill=C['text'])
    im.save(f'{folder}/{i}.png')
def storyboard_sheet(directory,output):
    w,h,n=800,450,3; rows=-(-len(CARD)//n); o=Image.new('RGB',((w+10)*n+10,(h+10)*rows+10),C['table'])
    for k,c in enumerate(CARD):
        with Image.open(os.path.join(directory,f'{c[0]}.png')) as still:
            o.paste(still.resize((w,h),Image.LANCZOS),(10+k%n*(w+10),10+k//n*(h+10)))
    o.save(output,quality=90)
    print(o.size)


if __name__ == '__main__':
    got={'DATA'}|{q for c in CARD for q in c[6].split()}|({'LIT'} if all(c[5] for c in CARD if set(c[6].split())&{'S1','P1','L6','P2','P3','P8','L1'}) else set())
    check('navigation',got)
    os.makedirs('out',exist_ok=True)
    for c in CARD: one(*c)
    if '--plates' in sys.argv:
        os.makedirs('plates',exist_ok=True)
        for c in CARD: one(*c,plate=True)
    storyboard_sheet('out','out/storyboard_navigation.jpg')
