"""Layered takes for the navigation film, at the approved v317 cameras."""
import contextlib
import json
from functools import cached_property, lru_cache

import numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageOps

import section as sec
from card import CARD, bend_ring, confidence_scale, numbers, pill, shade
from motion_navigation import Film, FPS, HEIGHT, SIZE, SOURCE, WIDTH, blend, load, project, report_xy
from navigation_sections import Section, reveal
from notes import draw_notes
from style import C, FONT, FT, PLACE


def paste(target, overlay, xy=(0,0)):
    target.paste(overlay, xy, overlay if overlay.mode == "RGBA" else None)


def path_at(points, stage):
    xy = np.asarray(points, dtype=float)
    d = np.r_[0., np.cumsum(np.linalg.norm(np.diff(xy, axis=0), axis=1))]
    limit = d[-1]*stage
    end = np.array([np.interp(limit, d, xy[:, i]) for i in (0,1)])
    path = [tuple(p) for p in xy[d<limit]]+[tuple(end)]
    i = min(len(xy)-2, max(0, np.searchsorted(d, limit, side="right")-1))
    return path, end, xy[i+1]-xy[i]


def stroke(draw, points, amount, color, width):
    if amount > 0 and len(points) > 1:
        drawable = path_at(points, amount)[0]
        draw.line(drawable, fill=C[color], width=width, joint="curve")

def visible_path(points):
    """Clip each recorded leg to the camera window without moving the reports."""
    segments = []
    for a,b in zip(points, points[1:]):
        lo,hi=0.,1.
        for x,delta,bound in zip(a,b-a,SIZE):
            if delta:
                outside=sorted((-x/delta,(bound-1-x)/delta))
                lo,hi=max(lo,outside[0]),min(hi,outside[1])
            elif not 0<=x<bound:
                hi=-1.
        if lo<=hi:
            if not segments or not np.allclose(segments[-1][-1],a+(b-a)*lo):
                segments.append([a+(b-a)*lo])
            segments[-1].append(a+(b-a)*hi)
    return np.asarray(max(segments,key=lambda s: np.linalg.norm(np.diff(s,axis=0),axis=1).sum()))


def ship(draw, end, direction):
    length = np.linalg.norm(direction)
    if length < 1e-6:
        direction = np.array([1.,0.])
        length = 1
    v = direction/length
    n = np.array([-v[1],v[0]])
    outline = [end+v*13, end-v*10+n*7, end-v*7, end-v*10-n*7]
    draw.polygon([tuple(p) for p in outline], fill=C["shore"], outline=C["ink"], width=2)


def dock_marker(image, points, amount, moving):
    path, end, direction = path_at(points, amount)
    draw = ImageDraw.Draw(image)
    if amount > 0:
        draw.line(path, fill=C["ink"], width=8, joint="curve")
        draw.line(path, fill=C["track"], width=5, joint="curve")
    if moving:
        ship(draw, end, direction)


def wash_tag(image, text, xy, color):
    pill(ImageDraw.Draw(image), *xy, text, C[color], C["ink"])


def dimension(image, xy, amount, cap=12):
    x, top, bottom = xy
    end = top+(bottom-top)*amount
    draw = ImageDraw.Draw(image)
    draw.line((x,top,x,end), fill=C["ink"], width=8)
    draw.line((x,top,x,end), fill=C["text"], width=4)
    for y in (top,end):
        draw.line((x-cap,y,x+cap,y), fill=C["ink"], width=8)
        draw.line((x-cap,y,x+cap,y), fill=C["text"], width=4)


class LayeredFilm(Film):
    def __init__(self, animatic, assets, phase):
        super().__init__(animatic, assets, phase)
        self.timeline = json.loads((assets/"timeline.json").read_text())
        self.cues = json.loads((assets/"cues.json").read_text())
        self.rendered = assets/phase/"layers"
        self.card_fields = {entry[0]: entry for entry in CARD}
        self.last_frame = (None, None)
        with contextlib.chdir(assets):
            import port
        self.port = port
        self.sections = {name: Section(SOURCE/"v317", name) for name in ("p1","l6","p2","cut")}

    @lru_cache
    def plate(self, name):
        return load(self.rendered/f"{name}.png").resize(SIZE, Image.Resampling.BICUBIC)

    @lru_cache
    def raw(self, name):
        return load(self.cards/"sb"/f"{name}.png")

    @lru_cache
    def metadata(self, name):
        return json.loads((self.rendered/f"{name}.json").read_text())

    @lru_cache
    def approved_data(self, name):
        return json.loads((self.cards/"sb"/f"{name}.json").read_text())

    @lru_cache
    def chart(self, id_, dataset, rendered=False):
        metadata = (self.metadata if rendered else self.approved_data)(dataset)
        _, place, *_ = self.card_fields[id_]
        layer = Image.new("RGBA", SIZE)
        numbers(ImageDraw.Draw(layer), id_, place, metadata)
        return layer

    def finish(self, name, image, *, gold=None, quote=True):
        if gold is not None:
            paste(image, gold)
        _, place, _, _, quotation, _, _ = self.card_fields[name]
        if place is not None:
            shade(image, *((20,130) if name == "f6" else (40,230)), .72)
        if quotation and quote:
            image = image.transpose(Image.Transpose.FLIP_TOP_BOTTOM)
            shade(image, 30, 170, .75)
            image = image.transpose(Image.Transpose.FLIP_TOP_BOTTOM)
        return self.titles(name, image)

    def events(self, shot, time):
        from motion_navigation import ease
        result = {}
        for key, (_, _, start, end) in self.cues[shot].items():
            if end == start:
                result[key] = float(time >= start)
            else:
                progress = min(1., max(0., (time-start)/(end-start)))
                # The Blender manifest already eases each of the sheet's 64 poses.
                result[key] = progress if (shot,key) == ("el","sheet") else ease(progress)
        return result

    @lru_cache
    def planned_path(self, cam):
        return np.asarray([self.port.at(p,cam) for p in self.port.T])

    @cached_property
    def strait_path(self):
        points = report_xy(SOURCE/"v317/ais/favorite_tracks.csv", PLACE["favorite"]["track"][0])
        with np.load(SOURCE/"v317/favorite.npz") as data:
            box = data["box"]
        valid = ((points >= box[[0,2]]) & (points <= box[[1,3]])).all(axis=1)
        return visible_path(project(points[valid], "favorite", "OBLIQUE", .08))

    @lru_cache
    def port_base(self, name, cam):
        image = self.plate(name).copy()
        draw = ImageDraw.Draw(image)
        self.port.dots(draw, self.metadata(name), cam=cam)
        self.port.signs(draw, cam, words=cam=="PLAN")
        return image

    def f0(self,p):
        if p["ship"] == 1:
            image = self.still["f0"]
            amount = p["question"]
            if 0 < amount < 1:
                ring = image.copy()
                x,y = self.port.at((2100,5305))
                radius = min(24, 48*amount)
                ImageDraw.Draw(ring).ellipse((x-radius,y-radius,x+radius,y+radius),
                                             outline=C["text"],width=3)
                return blend(image,ring,min(1.,4*(1-amount)))
            return image
        image = self.port_base("port-before","PLAN").copy()
        target = self.plate("port-breaks")
        for key, (point,radius), gap in zip(("first","second"),self.port.marks(),
                                            self.port.J["chart"]["breaks"],strict=True):
            amount=p[key]
            if amount <= 0:
                continue
            x,y = np.mean([self.port.at(xy) for xy in gap["at"]],axis=0)
            span = 190 if radius > 30 else 89
            box = (round(x-span),round(y-span),round(x+span),round(y+span))
            region = target.crop(box)
            initial = self.plate("port-before").crop(box)
            # The two faces share all their geometry. Limit the reveal to pixels that turn red.
            color = np.asarray(region,dtype="i2")
            old = np.asarray(initial,dtype="i2")
            changed = (color[:,:,0]-old[:,:,0]>32)&(old[:,:,2]-color[:,:,2]>16)
            front = np.arange(region.width) < amount*region.width
            mask = Image.fromarray((255*(changed & front)).astype("uint8"))
            image.paste(region,box[:2],mask)
            overlay=Image.new("RGBA",SIZE)
            self.port.shut(ImageDraw.Draw(overlay),point[0],point[1],radius)
            paste(image,overlay,(0,-round(35*(1-amount))))
        path = self.planned_path("PLAN")
        visible = (p["berth"]>0 and p["ship"]<1)
        dock_marker(image,path,p["ship"],visible)
        return self.finish("f0",image)

    def k1(self,p):
        base = self.plate("bend-plain").copy()
        if p["camera"] < 1:
            scale=1+1.16*p["camera"]
            position=np.asarray(self.port.at((2100,5305)))
            bend=np.asarray(self.approved_data("k1")["mark"]["bend"][:2])
            u,v=position-((1-p["camera"])*position+p["camera"]*bend)/scale
            crop=self.raw("f0").transform(
                SIZE,Image.Transform.AFFINE,(1/scale,0,u,0,1/scale,v),Image.Resampling.BICUBIC)
            base=blend(crop,base,max(0,(p["camera"]-.54)/.46))
        if p["lines"]:
            reveal(base,self.raw("k1"),p["lines"])
        gold = Image.new("RGBA",SIZE)
        reveal(gold,self.chart("k1","k1"),p["soundings"])
        if p["between"]:
            x,y=self.approved_data("k1")["mark"]["bend"][:2]
            r=27*p["between"]
            ImageDraw.Draw(gold).arc((x-r,y-r,x+r,y+r),-90,-90+360*p["between"],
                                    fill=C["text"],width=5)
        return self.finish("k1",base,gold=gold)

    def lead(self,p):
        image=self.raw("k1").copy()
        box=(WIDTH//2,0,WIDTH,HEIGHT)
        first = self.plate("product-no-lines").crop(box)
        final = self.raw("product-plan").crop(box)
        right = Image.new("RGB",first.size)
        right.paste(first)
        reveal(right,final,p["between"])
        width=round(right.width*p["layer"])
        if width:
            offset=right.width-width
            image.paste(right.crop((offset,0,right.width,HEIGHT)),(WIDTH//2+offset,0))
            x=WIDTH-width
            ImageDraw.Draw(image).line((x,205,x,HEIGHT), fill=C["text2"],width=2)
        shade(image,40,260,.72)
        paste(image,self.chart("k1","k1"))
        bend_ring(ImageDraw.Draw(image),*self.approved_data("k1")["mark"]["bend"][:2])
        mask = self.type_masks["lead"]
        header = (0,0,WIDTH,205)
        image.paste(self.still["lead"].crop(header),header[:2],mask.crop(header))
        if p["constraints"]:
            caption = (0,HEIGHT-101,WIDTH,HEIGHT)
            alpha = mask.crop(caption).point(lambda v: round(v*p["constraints"]))
            image.paste(self.still["lead"].crop(caption),caption[:2],alpha)
        return image

    def strait(self,name,p):
        if name=="f2a":
            if p["ship"] == 1:
                return self.still["f2a"]
            base=self.plate("strait-chart").copy()
            band=self.plate("strait-band")
            end=round(HEIGHT*p["red"])
            if end:
                base.paste(band.crop((0,HEIGHT-end,WIDTH,HEIGHT)),(0,HEIGHT-end))
            gold=self.strait_dots.copy()
            reveal(gold,self.chart(name,"f2a"),p["depth"])
            dock_marker(base,self.strait_path,p["ship"],0<p["ship"]<1)
        else:
            if p["bed"] == 1:
                rest = self.still["f2b"]
                if not 0 < p["question"] < 1:
                    return rest
                annotated = rest.copy()
                selected = self.strait_soundings[::max(1,len(self.strait_soundings)-1)]
                self.question_marks(ImageDraw.Draw(annotated),selected,p["question"])
                return blend(rest,annotated,min(1.,4*(1-p["question"])))
            base=self.plate("strait-band").copy()
            dock_marker(base,self.strait_path,1,False)
            end=round(HEIGHT*p["bed"])
            if end:
                rebuilt=self.rebuilt_strait
                base.paste(rebuilt.crop((0,HEIGHT-end,WIDTH,HEIGHT)),(0,HEIGHT-end))
            gold=Image.new("RGBA",SIZE)
            if end < HEIGHT:
                paste(gold,self.strait_dots.crop((0,0,WIDTH,HEIGHT-end)))
            draw=ImageDraw.Draw(gold)
            waterline=HEIGHT*(1-p["bed"])
            highlighted=[entry for entry in self.strait_soundings[:round(p["soundings"]*8)]
                         if entry[1]<waterline]
            for i,(x,y,value) in enumerate(highlighted):
                draw.ellipse((x-7,y-7,x+7,y+7),fill=C["charted"],outline=C["ink"],width=2)
                if i<4 or p["depths"]:
                    draw.text((x+12,y),f"{value:.0f}",font=sec.f(23),anchor="lm",
                              fill=C["label"],stroke_fill=C["ink"],stroke_width=2)
        return self.finish(name,base,gold=gold)

    @cached_property
    def strait_dots(self):
        layer=Image.new("RGBA",SIZE)
        draw=ImageDraw.Draw(layer)
        for x,y,_ in self.metadata("strait-band")["soundings"]:
            draw.ellipse((x-4,y-4,x+4,y+4),fill=C["charted"],outline=C["ink"])
        return layer

    @cached_property
    def strait_soundings(self):
        best=[]
        for x,y,value in sorted(self.metadata("strait-band")["soundings"],key=lambda s:s[1]):
            if 215<y<900 and np.linalg.norm(self.strait_path-(x,y),axis=1).min()<140:
                if all(abs(y-v)>67 for _,v,_ in best):
                    best.append((x,y,value))
        return best

    @cached_property
    def rebuilt_strait(self):
        image=self.raw("f2b").copy()
        paste(image,self.chart("f2b","f2b"))
        return image

    @staticmethod
    def question_marks(draw,points,amount):
        r=11+15*amount
        for x,y,*_ in points:
            draw.ellipse((x-r,y-r,x+r,y+r),outline=C["text"],width=3)

    @staticmethod
    def contour(draw, segments, amount, width=3, color="charted"):
        if not amount:
            return
        ordered=sorted(segments,key=lambda pair:(pair[0][1],pair[0][0]))
        for a,b in ordered[:round(amount*len(ordered))]:
            draw.line((tuple(a),tuple(b)),fill=C[color],width=width)

    def elastic(self,p):
        n=round(p["sheet"]*63)
        if self.phase=="draft" and n!=63:
            n-=n%5
        path=self.rendered/"el"/f"{n:03}.png"
        area=(985,190,WIDTH,986)
        raster=load(path).resize(SIZE,Image.Resampling.LANCZOS)
        image=self.still["el"].copy()
        image.paste(raster.crop(area),area[:2],self.sheet_panel_mask)
        if p["flat"] < 1:
            # Keep the figure in place and let the badges enter with their words.
            x0,y0,x1,y1=544,883,815,947
            image.paste(self.raw("el").crop((x0,y0,x1,y1)),(x0,y0))
        if p["sheet"] == 0:
            x0,y0,x1,y1=1394,884,1650,946
            image.paste(raster.crop((x0,y0,x1,y1)),(x0,y0))
        if p["points"] or p["laws"]:
            draw=ImageDraw.Draw(image)
            marks=self.approved_data("el")["soundings"][4:]
            for i,(x,y,depth) in enumerate(marks):
                if p["points"]*len(marks)>i:
                    draw.text((x+12,y),f"{depth:.0f} ft",font=sec.f(24),fill=C["charted"],
                              stroke_width=2,stroke_fill=C["ink"])
        if p["fold"] and not p["sheet"]:
            points=self.approved_data("el")["soundings"]
            low,high=min(points[:4],key=lambda pt:pt[2]),max(points[:4],key=lambda pt:pt[2])
            if p["fold"]>.6:
                draw=ImageDraw.Draw(image)
                for x,y,depth in (low,high):
                    draw.text((x-10,y-14),f"{depth:.0f} ft",font=sec.f(24),anchor="rm",
                              fill=C["charted"],stroke_width=2,stroke_fill=C["ink"])
        if p["laws"] < 1:
            area=(1460,46,1872,104)
            unlettered=self.raw("el").copy()
            shade(unlettered,40,230,.72)
            image.paste(blend(unlettered.crop(area),image.crop(area),p["laws"]),area[:2])
        return image

    def section(self,name,p):
        if name=="cut" and p["section"] < 1:
            previous=self.still["f3b"].copy()
            return blend(previous,self.section_trace,p["section"])
        if name=="p1":
            image=self.sections[name].frame(p["red"],p["white"])
        elif name=="l6":
            image=self.sections[name].frame(p["red"],p["white"])
        elif name=="p2":
            image=self.sections[name].frame(1,.51*p["steep"]+.49*p["level"])
        else:
            image=self.sections[name].frame(1,p["bed"],p["bed"])
        if name=="p1" and p["shelf"] and not p["white"]:
            x,datum,charted = self.sections[name].shelf_mark
            dimension(image,(x-30,datum,charted),p["shelf"],cap=16)
        if name=="p1" and not p["place"]:
            return image
        return self.finish(name,image)

    def head(self,p):
        image=self.plate("head-plain").copy()
        data=self.approved_data("head")
        draw_notes(image,data,profile_progress={"steep":p["headland"],"gentle":p["bay"],
                                                "shore":p["shore"]})
        return self.finish("head",image)

    @cached_property
    def pair_off(self):
        off=self.raw("p8-off")
        pair=Image.new("RGB",SIZE)
        crop=off.crop((480,0,1440,HEIGHT))
        pair.paste(crop,(0,0))
        pair.paste(crop,(960,0))
        data=self.approved_data("p8-off")
        metadata={k: [] for k in ("labels","soundings","strokes","notes","profiles")}
        metadata["paired"]=True
        for shift in (-480,480):
            for key in ("labels","soundings"):
                metadata[key].extend([x+shift,y,z] for x,y,z in data[key] if 480<x<1440)
        draw_notes(pair,metadata)
        draw=ImageDraw.Draw(pair)
        draw.line((960,0,960,HEIGHT),fill=C["shade"],width=5)
        return pair

    def p8(self,p):
        image=self.pair_off.copy()
        if p["away"]:
            box=(960,0,WIDTH,HEIGHT)
            after=self.raw("p8").crop(box)
            image.paste(blend(image.crop(box),after,p["away"]),(960,0))
        draw=ImageDraw.Draw(image)
        for x,label,amount in ((70,"Without the rule",p["along"]),(1030,"With the rule",p["loop"])):
            if amount and (not p["away"] or x==70):
                draw.text((x,215),label,fill=C["text"],font=sec.f(46),stroke_width=2,stroke_fill=C["shade"])
        return self.finish("p8",image)

    def bay(self,p):
        if p["pit"]:
            return self.still["bay"]
        image=self.plate("bay-relief").copy()
        reveal(image,self.plate("bay-plain"),p["relief"])
        draw=ImageDraw.Draw(image)
        for line in self.metadata("bay-plain")["axis"]:
            stroke(draw,line,p["axis"],"axis",5)
        if p["axis"]:
            wash_tag(image,"Deep axis",(300,560),"axis")
        image = self.finish("bay",image,gold=self.chart("bay","bay"))
        if p["bank"]:
            x,y,_ = self.approved_data("bay")["mark"]["bank"]
            draw = ImageDraw.Draw(image)
            draw.line((x,y,x+90,y-150),fill=C["text"],width=4)
            width = draw.textlength("Bank",font=sec.f(30))+44
            wash_tag(image,"Bank",(x+90-width/2,y-175),"text")
        return image

    def delta(self,name,p):
        if name=="f3a":
            image=self.plate("delta-flat").copy()
            reveal(image,self.raw("f3a"),p["channel"])
            if 0 < p["joins"] < 1:
                marked = image.copy()
                draw=ImageDraw.Draw(marked)
                for i, edge in enumerate(self.flat_joins):
                    progress=min(1,max(0,3.6*p["joins"]-i))
                    stroke(draw,edge,progress,"text",4)
                image = blend(image,marked,min(1.,6*(1-p["joins"])))
            gold=self.chart(name,"f3a")
        else:
            image=self.raw("f3a").copy()
            reveal(image,self.raw("f3b"),p["bed"])
            gold=self.chart(name,"f3b" if p["bed"]>=1 else "f3a")
        return self.finish(name,image,gold=gold)

    @cached_property
    def flat_joins(self):
        with np.load(SOURCE/"v317/lmoeenaive.npz") as mesh:
            faces=mesh["F"]
            edges=np.unique(np.sort(np.concatenate((faces[:,[0,1]],faces[:,[1,2]],
                                                   faces[:,[0,2]])),axis=1),axis=0)
            xyz=mesh["V"][edges]
        crossing=xyz[(xyz[:,:,1].min(1)<4900)&(xyz[:,:,1].max(1)>5060)&
                     (xyz[:,:,0].mean(1)>3130)&(xyz[:,:,0].mean(1)<4020)]
        chosen=sorted(crossing,key=lambda edge:abs(edge[:,0].mean()-3600))[:3]
        vertical_scale=PLACE["lmoeenaive"]["sea"]/1000
        return [project(edge[:,:2],"lmoeenaive","OBLIQUE",edge[:,2]*vertical_scale)
                for edge in sorted(chosen,key=lambda edge:edge[:,0].mean())]

    @cached_property
    def bend_computed(self):
        with np.load(SOURCE/"v317/cooper.npz") as surface:
            bounds=surface["box"]
            sections=np.concatenate([surface[f"ft{depth}"] for depth in (21,24,27)])[:,:,:2]
        sections=sections[((sections >= bounds[[0,2]]) & (sections <= bounds[[1,3]])).all((1,2))]
        return project(sections.reshape(-1,2),"cooper","OBLIQUE",.011).reshape(-1,2,2)

    @cached_property
    def bend_chart_dots(self):
        layer = Image.new("RGBA", SIZE)
        draw = ImageDraw.Draw(layer)
        for x,y,_ in self.metadata("bend-closed")["soundings"]:
            draw.ellipse((x-6,y-6,x+6,y+6),fill=C["charted"],outline=C["ink"],width=2)
        return layer

    def f1(self,p):
        image=self.plate("bend-closed").copy()
        draw=ImageDraw.Draw(image)
        callouts = Image.new("RGBA", SIZE)
        leader = ImageDraw.Draw(callouts)
        if p["bend"]:
            bend_ring(draw,*self.approved_data("f1")["mark"]["bend"][:2])
        if p["tide"] and p["channel"]<1:
            tag=Image.new("RGBA",SIZE)
            wash_tag(tag,f"Tide +{self.port.J['level_m']/FT:.1f} ft",(74,186),"curve")
            width=round(250*p["tide"])
            paste(callouts,tag.crop((70,180,70+width,244)),(70,180))
        for name,key in (("18","eighteen"),("30","thirty")):
            if p[key]:
                self.contour(draw,self.metadata("bend-closed")["contours"][name],p[key],5)
                positions=[(x,y) for x,y,d in self.metadata("bend-closed")["labels"] if round(d)==int(name)]
                if positions:
                    x,y=min(positions,key=lambda pt:(pt[0]-1060)**2+(pt[1]-580)**2)
                    label_x = 1155 if key == "eighteen" else 790
                    leader.line((x,y,label_x+54,748),fill=C["ink"],width=5)
                    leader.line((x,y,label_x+54,748),fill=C["charted"],width=2)
                    wash_tag(callouts,f"{name} ft",(label_x,748),"charted")
        self.contour(draw,self.bend_computed,p["white"],3,"text")
        gold=self.chart("f1","bend-closed",True)
        if p["eighteen"]:
            muted = gold.copy()
            muted.putalpha(gold.getchannel("A").point(lambda a: round(a*(1-.8*p["eighteen"]))))
            gold = muted
        paste(image,gold)
        paste(image,self.bend_chart_dots)
        if p["channel"]:
            opened = self.raw("f1").copy()
            paste(opened,self.chart("f1","f1"))
            reveal(image,opened,p["channel"])
        opacity = max(0., 1-4*p["channel"])
        if opacity:
            callouts.putalpha(callouts.getchannel("A").point(lambda a: round(a*opacity)))
            paste(image,callouts)
        return self.finish("f1",image)

    def confidence(self,p):
        image=blend(self.raw("f1"),self.raw("f4"),p["support"])
        labels=Image.new("RGBA",SIZE)
        reveal(labels,self.chart("f4","f4"),p["green"])
        draw=ImageDraw.Draw(labels)
        key=Image.new("RGBA",SIZE)
        confidence_scale(ImageDraw.Draw(key))
        x,y,_=self.approved_data("f4")["mark"]["bend"]
        bend_ring(draw,x,y)
        if p["caution"]:
            r=30+10*p["caution"]
            draw.ellipse((x-r,y-r,x+r,y+r),outline=C["amber"],width=4)
        image=self.finish("f4",image,gold=labels)
        left=round(1820-420*p["fade"])
        if left<1820:
            box=(left,60,1820,143)
            paste(image,key.crop(box),box[:2])
        return image

    @cached_property
    def hand_geometry(self):
        with contextlib.chdir(self.assets):
            crosses,hops=self.port.hand_geometry()
        crosses=sorted(crosses,key=lambda p:(p[0],p[1]))
        arrows=[self.port.hand_arrow(a,b)/2 for a,b in zip(hops,hops[1:])]
        return np.asarray(crosses)/2,np.asarray(hops)/2,arrows

    def manual(self,p):
        if p["hop"] == 1:
            return self.still["f5b"]
        image=self.plate("hand-chart").copy()
        draw=ImageDraw.Draw(image)
        crosses, positions, arrows=self.hand_geometry
        for i,(x,y) in enumerate(crosses):
            t=min(1,max(0,p["cross"]*len(crosses)-i))
            if t:
                r=12*t
                draw.line((x-r,y-r,x+r,y+r), fill=C["gap"],width=6)
                draw.line((x-r,y+r,x+r,y-r), fill=C["gap"],width=6)
        for i,(x,y) in enumerate(positions):
            stage=p["hop"]*len(positions)-i
            if stage>0:
                draw.ellipse((x-24,y-24,x+24,y+24),fill=C["go"],outline=C["text"],width=4)
            if i<len(arrows) and stage>0:
                path,end,tangent=path_at(arrows[i],min(1,stage))
                if len(path)>1:
                    sec.dash(draw,path,C["text"],6,19,10)
                    ship(draw,end,tangent)
        self.port.dots(draw,self.metadata("hand-chart"),cam="BEND",few=0)
        return self.finish("f5b",image)

    @cached_property
    def profile(self):
        with contextlib.chdir(self.assets):
            return self.port.bow_profile()

    @lru_cache(maxsize=2)
    def bow(self, level):
        image=self.port.draw_bow(self.profile,level)
        shifted=image.crop((0,0,WIDTH,HEIGHT-110))
        result=Image.new("RGB",SIZE)
        result.paste(image.crop((0,0,WIDTH,1)).resize((WIDTH,110)),(0,0))
        result.paste(shifted,(0,110))
        return result

    def tide(self,p):
        level=self.port.J["level_m"]*p["tide"]
        image=self.bow(level).copy()
        u,bed,_,band=self.profile
        keel=710.+24*(self.port.J["ship"]["draught_m"]-level)
        if p["keel"]:
            bottom=710.+24*np.interp(0,u,bed)
            marker=image.copy()
            dimension(marker,(1490,keel,bottom),min(1.,p["keel"]*2),cap=23)
            image=blend(image,marker,min(1.,2*(1-p["keel"])))
        elif 0<p["chart"]<1:
            top=710+24*band
            marker=image.copy()
            dimension(marker,(480,top,keel),min(1.,p["chart"]*1.6),cap=33)
            image=blend(image,marker,min(1.,6*(1-p["chart"])))
        return self.finish("f5",image)

    def departure(self,p):
        if p["ship"] == 1:
            return self.still["f6"]
        image=self.still["f6"].copy()
        bed=self.port_base("pair-breaks","PAIR").copy()
        act=self.port_base("pair-open","PAIR")
        reveal(bed,act,p["open"])
        path=self.planned_path("PAIR")
        dock_marker(bed,path,p["ship"],0<p["ship"]<1)
        draw=ImageDraw.Draw(bed)
        self.port.pill(draw,1130,716,"Rebuilt seabed",C["go"],C["text"],36)
        image.paste(bed.crop((0,336,WIDTH,816)),(0,600))
        # The divider and tide badge are stationary editorial layers.
        image.paste(self.still["f6"].crop((0,595,WIDTH,605)),(0,595))
        image.paste(self.still["f6"].crop((29,575,175,626)),(29,575))
        if p["chart"] == 0:
            width=ImageDraw.Draw(image).textlength("By the chart",font=self.port.f(36)) + 1.4*36
            box=(1126,496,1135+round(width),564)
            image.paste(self.plate("pair-breaks").crop((box[0],box[1]+216,box[2],box[3]+216)),box[:2])
        if p["way"] and not p["chart"]:
            x,y=self.port.at(self.port.BERTH,"PAIR")
            self.question_marks(ImageDraw.Draw(image),[(x,y-216)],p["way"])
        return image

    @lru_cache
    def flat_bend(self, view):
        if view == "plan":
            image = self.raw("k1").copy()
            data = self.approved_data("k1")
        else:
            image = self.plate("bend-chart").copy()
            data = self.metadata("bend-chart")
        dots = ImageDraw.Draw(image)
        for x,y,_ in data["soundings"]:
            dots.ellipse((x-5,y-5,x+5,y+5),fill=C["charted"],outline=C["ink"],width=2)
        return ImageOps.fit(image,(872,394),Image.Resampling.LANCZOS)

    def outputs(self,p):
        still=self.still["get"]
        image=still.copy()
        if p["title"]<1:
            title=still.crop((0,0,WIDTH,115))
            image.paste(blend(Image.new("RGB",title.size,C["table"]),title,p["title"]),(0,0))
        for i,key in enumerate(("contours","seabed","trust","clearance")):
            x,y=70+i%2*908,125+i//2*466
            tile=self.flat_bend("plan" if i == 0 else "oblique").copy()
            reveal(tile,still.crop((x,y,x+872,y+394)),p[key])
            image.paste(tile,(x,y))
            if not p[key]:
                ImageDraw.Draw(image).rectangle((x,y+400,x+871,y+453),fill=C["table"])
        return image

    def frame(self,row,i,index):
        name=row["shot"]
        if i >= row["frames"]-21:
            return self.still[name]
        p=self.events(name,(row["start_frame"]+i)/FPS)
        key=(name,tuple(p.values()))
        if key==self.last_frame[0]:
            return self.last_frame[1]
        image=self.take(name,p)
        self.last_frame=(key,image)
        return image

    def take(self,name,p):
        if name in ("f2a","f2b"):
            return self.strait(name,p)
        if name in self.sections:
            return self.section(name,p)
        if name in ("f3a","f3b"):
            return self.delta(name,p)
        render={
            "f0": self.f0, "k1": self.k1, "lead": self.lead, "el": self.elastic,
            "head": self.head, "p8": self.p8, "bay": self.bay, "f1": self.f1,
            "f4": self.confidence, "f5b": self.manual, "f5": self.tide,
            "f6": self.departure, "get": self.outputs,
        }
        return render[name](p) if name in render else self.still[name]
