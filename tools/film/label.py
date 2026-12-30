import sys
from PIL import Image,ImageDraw,ImageFont
n,st=sys.argv[1:3]; im=Image.open(f'{n}-{st}.png').convert('RGB'); W,H=im.size
g=Image.new('L',(1,H)); [g.putpixel((0,y),int(170*max(0,1-y/250)**1.3+190*max(0,(y-H+130)/130)**1.2)) for y in range(H)]; im.paste('#07121b',(0,0),g.resize((W,H)))
d=ImageDraw.Draw(im); f=lambda s,w:ImageFont.truetype(f'/usr/share/fonts/truetype/lato/Lato-{w}.ttf',s)
place,src,band={'favorite':('Favorite Channel, Alaska','NOAA ENC US4AK5RJ','One depth area: 18 to 300 ft'),'rudyerd':('Rudyerd Bay, Alaska','NOAA ENC US4AK5IP','One depth area: 18 to 600 ft')}[n]
d.text((70,46),place,font=f(54,'Bold'),fill='#ffffff'); d.text((72,116),band if st=='before' else 'Seabed rebuilt from the same chart',font=f(31,'Regular'),fill='#dfe9ec')
def pill(y,t,c,ink): w=d.textlength(t,font=f(34,'Bold')); d.rounded_rectangle((W-w-130,y,W-70,y+58),29,fill=c); d.text((W-w-100,y+8),t,font=f(34,'Bold'),fill=ink)
if st=='before': pill(52,'Closed','#e5483c','#ffffff')
pill(124 if st=='before' else 52,{'favorite':'Real cruise ship track, July 2019','rudyerd':'Real cruise ship track, June 2017'}[n],'#ffc400','#1b1206')
sea,land={'favorite':(9,1.7),'rudyerd':(3.2,1.4)}[n]
d.text((72,H-54),f'{src}  ·  land USGS 3DEP  ·  vertical ×{sea:g} sea, ×{land:g} land'+'  ·  track AIS, MarineCadastre',font=f(22,'Regular'),fill='#c9d6da'); t='Advisory reconstruction, not for navigation'; d.text((W-72-d.textlength(t,font=f(22,'Regular')),H-54),t,font=f(22,'Regular'),fill='#c9d6da')
im.save(f'{n}-{st}-titled.png')
