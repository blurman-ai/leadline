# Titles over the stills and the storyboard sheet. Texts come from NAVIGATION_SCREENPLAY.md.
import json,os
from PIL import Image,ImageDraw,ImageFont
from style import C,FONT,PLACE
f=lambda z,w='Bold':ImageFont.truetype(FONT.format(w),z)
def src(p,track=False): q=PLACE[p]; return f"NOAA ENC {q['cell']}  ·  land USGS 3DEP  ·  vertical ×{q['sea']:g} sea, ×{q['land']:g} land"+('  ·  track AIS, MarineCadastre' if track else '')
SH='Real cargo ship, 25 ft draught, July 2024'; CR='Real cruise ship track, July 2019'
CARD=[ # id, title, line, pills, quote, source
 ('f0','The chart says no','Cooper River: 21 ft needed, the band says 18 to 30',[('Closed','closed'),(SH,'track')],None,src('cooper',1)),
 ('f1','1  The safety contour jumps','Contours every metre between the charted ones',[('Charted 18 ft contour','charted'),('Shallower than 21 ft','closed')],'“you cannot keep 15 m contour everything will be blue” · second officer, LNG tanker, 2021',src('cooper')),
 ('f2a','2  One band closes a strait','Favorite Channel, Alaska: one depth area, 18 to 300 ft',[('Closed','closed'),(CR,'track')],'“conservative shallow-water portrayal in otherwise navigable waters” · Capt. R. Sharma, 2026',src('favorite',1)),
 ('f2b','2  The soundings open it','Seabed rebuilt from the same chart',[(CR,'track')],None,src('favorite',1)),
 ('f3a','3  Where should the line run?','Louisiana coast: flat triangles leave a shelf',[('Without seabed rules','closed')],'“the mariner has to draw more or less 50 NM of lines” · E. Caroletti, 2021',src('lmoee')),
 ('f3b','3  A channel keeps its bed','Same chart, same soundings',[('With seabed rules','green')],None,src('lmoee')),
 ('f3c','3  Steep off a headland, gentle in a bay','Lituya Bay, Alaska',[('With seabed rules','green')],None,src('lituya')),
 ('f4','4  Measured or guessed?','At the mark: 25 ft, confidence 0.09, Caution',[('Charted data here','green'),('Held between charted data','amber'),('Assumed','assumed')],'“you should not rely on these chartered depths” · master, product tanker, 2021',src('cooper')),
 ('f5','5  The tide','An 18 ft draught at the same bend',[],'“The safety contour does not consider the tide.” · second officer, car carrier, 2021','NOAA ENC US5SC1LO  ·  NOAA tide predictions, station 8664022  ·  vertical ×14'),
 ('f6','What you get','',[(SH,'track')],None,src('cooper',1)),
]
GET=['Contours every metre','Depth inside a wide band','A draft no-go line','What is measured, what is assumed','Tidal windows']
os.makedirs('out',exist_ok=True)
for i,title,line,pills,quote,foot in CARD:
    im=Image.open(f'sb/{i}.png').convert('RGB').resize((1920,1080)); W,H=im.size
    g=Image.new('L',(1,H)); [g.putpixel((0,y),int(175*max(0,1-y/250)**1.2+200*max(0,(y-H+(210 if quote else 130))/(210 if quote else 130))**1.1)) for y in range(H)]; im.paste(C['shade'],(0,0),g.resize((W,H)))
    d=ImageDraw.Draw(im); d.text((70,44),title,font=f(54),fill=C['text']); d.text((72,114),line,font=f(31,'Regular'),fill=C['text2']); y=52
    for t,c in pills:
        w=d.textlength(t,font=f(32)); d.rounded_rectangle((W-w-126,y,W-70,y+56),28,fill=C[c]); d.text((W-w-98,y+8),t,font=f(32),fill=C['ink'] if c in('track','charted','amber') else C['text']); y+=68
    if quote: d.text((72,H-112),quote,font=f(31,'Italic'),fill=C['text'])
    d.text((72,H-54),foot,font=f(22,'Regular'),fill=C['text3']); t='Advisory reconstruction, not for navigation'; d.text((W-72-d.textlength(t,font=f(22,'Regular')),H-54),t,font=f(22,'Regular'),fill=C['text3'])
    if os.path.exists(f'sb/{i}.json') and i in('f0','f1','f4','f6'):
        x,yy,_=json.load(open(f'sb/{i}.json'))['bend']; [d.ellipse((x-r,yy-r,x+r,yy+r),outline=c,width=w) for r,c,w in((30,C['shade'],10),(28,C['text'],5))]
    if i=='f6':
        d.rounded_rectangle((720,640,1420,1010),30,fill=C['shade'])
        for k,t in enumerate(GET): d.ellipse((756,676+k*66,772,692+k*66),fill=C['track']); d.text((796,660+k*66),t,font=f(36),fill=C['text'])
    im.save(f'out/{i}.png')
w,h=960,540; o=Image.new('RGB',(w*2+30,(h+10)*5+10),C['table'])
for k,c in enumerate(CARD): o.paste(Image.open(f'out/{c[0]}.png').resize((w,h),Image.LANCZOS),(10+(k%2)*(w+10),10+(k//2)*(h+10)))
o.save('out/storyboard_navigation.jpg',quality=90); print(o.size)
