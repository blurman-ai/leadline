"""Layered takes for the navigation film, at the approved v317 cameras."""
import contextlib
import json
from functools import cached_property, lru_cache

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFont, ImageOps

import section as sec
from card import CARD, bend_ring, confidence_scale, numbers, pill, shade
from motion_navigation import Film, FPS, HEIGHT, SIZE, SOURCE, WIDTH, blend, load, method_tiles, project, report_xy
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
        margin = 24
        for x,delta,bound in zip(a,b-a,SIZE):
            if delta:
                outside=sorted(((-margin-x)/delta,(bound-1+margin-x)/delta))
                lo,hi=max(lo,outside[0]),min(hi,outside[1])
            elif not -margin<=x<bound+margin:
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
    outline = [end+v*18, end+v*4+n*13, end-v*16+n*13,
               end-v*16-n*13, end+v*4-n*13]
    draw.polygon([tuple(p) for p in outline], fill=C["text"], outline=C["ink"], width=3)


class Track:
    def __init__(self, points):
        self.points = points
        self.layer = Image.new("RGBA", SIZE)
        draw = ImageDraw.Draw(self.layer)
        path = list(map(tuple, points))
        draw.line(path, fill=C["ink"], width=12, joint="curve")
        draw.line(path, fill=C["track_cream"], width=8, joint="curve")

    def draw(self, image, amount, marker=True):
        if amount == 1:
            paste(image, self.layer)
        elif amount > 0:
            path, end, direction = path_at(self.points, amount)
            mask = Image.new("L", SIZE)
            ImageDraw.Draw(mask).line(path, fill=255, width=16, joint="curve")
            image.paste(self.layer, (0, 0), ImageChops.multiply(mask, self.layer.getchannel("A")))
            if marker:
                ship(ImageDraw.Draw(image), end, direction)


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
        viewer = self.cards/"out/open.png"
        if viewer.is_file():
            self.still["open"] = load(viewer)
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
        tick = round(time*FPS)
        for key, (_, _, start, end) in self.cues[shot].items():
            start, end = round(start*FPS), round(end*FPS)
            if end == start:
                result[key] = float(tick >= start)
            else:
                progress = min(1., max(0., (tick-start)/(end-start)))
                # The Blender manifest already eases each of the sheet's 64 poses.
                result[key] = progress if (shot,key) == ("el","sheet") else ease(progress)
        return result

    @lru_cache
    def planned_path(self, cam):
        return np.asarray([self.port.at(p,cam) for p in self.port.T])

    @lru_cache
    def departure_track(self, cam):
        return Track(self.planned_path(cam))

    @cached_property
    def alaska_track(self):
        return Track(self.strait_path)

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
        return self.finish("f0", self.departure_map(p))

    def departure_map(self,p):
        image = self.plate("port-before").copy()
        target = self.plate("port-breaks")
        marks = self.port.marks()
        divide = round((marks[0][0][0]+marks[1][0][0])/2)
        signs = Image.new("RGBA",SIZE)
        sign_draw = ImageDraw.Draw(signs)
        for key, (point,radius), left, right in zip(("first","second"),marks,
                                                 (0,divide),(divide,WIDTH),strict=True):
            amount=p[key]
            if amount <= 0:
                continue
            box = (left,0,right,HEIGHT)
            region = target.crop(box)
            mask = self.closure_mask("port",box)
            if bounds := mask.getbbox():
                edge = round(bounds[0]+amount*(bounds[2]-bounds[0]))
                image.paste(region.crop((0,0,edge,HEIGHT)),box[:2],mask.crop((0,0,edge,HEIGHT)))
            self.port.shut(sign_draw,point[0],point[1]-round(35*(1-amount)),radius)
        draw = ImageDraw.Draw(image)
        self.port.dots(draw,self.metadata("port-before"),cam="PLAN")
        self.port.signs(draw,"PLAN")
        paste(image,signs)
        self.departure_track("PLAN").draw(image,p["ship"])
        return image

    @lru_cache
    def closure_mask(self, name, box):
        quiet = "port-before" if name == "port" else "pair-muted"
        bright = np.asarray(self.plate(f"{name}-breaks").crop(box), dtype="i2")
        muted = np.asarray(self.plate(quiet).crop(box), dtype="i2")
        painted = (bright[:,:,0]-muted[:,:,0]>25)&(bright[:,:,1]<muted[:,:,1]-15)
        return Image.fromarray((255*painted).astype("uint8"))

    def k1(self,p):
        base = self.plate("bend-plain").copy()
        if p["camera"] < 1:
            scale=1+1.16*p["camera"]
            position=np.asarray(self.port.at((2100,5305)))
            bend=np.asarray(self.approved_data("k1")["mark"]["bend"][:2])
            u,v=position-((1-p["camera"])*position+p["camera"]*bend)/scale
            crop=self.departure_map(dict(first=1,second=1,ship=1)).transform(
                SIZE,Image.Transform.AFFINE,(1/scale,0,u,0,1/scale,v),Image.Resampling.BICUBIC)
            base=blend(crop,base,max(0,(p["camera"]-.54)/.46))
            return self.finish("f0",base)
        if p["lines"]:
            reveal(base,self.raw("k1"),p["lines"])
        gold = Image.new("RGBA",SIZE)
        reveal(gold,self.chart("k1","k1"),p["soundings"])
        if p["soundings"] == 1:
            bend_ring(ImageDraw.Draw(gold),*self.approved_data("k1")["mark"]["bend"][:2])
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
            base=self.plate("strait-chart").copy()
            band=self.plate("strait-band")
            end=round(HEIGHT*p["red"])
            if end:
                base.paste(band.crop((0,HEIGHT-end,WIDTH,HEIGHT)),(0,HEIGHT-end))
            gold=self.strait_dots.copy()
            reveal(gold,self.chart(name,"f2a"),p["depth"])
            track = p["ship"]
        else:
            base=self.plate("strait-band").copy()
            track = 1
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
        title = "f2a" if name == "f2b" and p["bed"] < 1 else name
        paste(base,gold)
        self.alaska_track.draw(base,track)
        return self.finish(title,base)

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
        image=self.plate("strait-open").copy()
        paste(image,self.chart("f2b","f2b"))
        return image

    @staticmethod
    def contour(draw, segments, amount, width=3, color="charted"):
        if not amount:
            return
        ordered=sorted(segments,key=lambda pair:(pair[0][1],pair[0][0]))
        for a,b in ordered[:round(amount*len(ordered))]:
            draw.line((tuple(a),tuple(b)),fill=C[color],width=width)

    def elastic(self,p):
        if p["sheet"] == 1:
            return self.still["el"]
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
        return image

    def section(self,name,p):
        if name=="cut" and p["section"] < 1:
            previous=self.still["f3b"].copy()
            return blend(previous,self.section_trace,p["section"])
        if name=="p1":
            image=self.sections[name].frame(p["red"],p["white"],shelf=p["shelf"])
        elif name=="l6":
            image=self.sections[name].frame(p["red"],p["white"])
        elif name=="p2":
            image=self.sections[name].frame(1,.51*p["steep"]+.49*p["level"])
        else:
            image=self.sections[name].frame(1,p["bed"],p["ruler"],measurement=p["measurement"])
            if not p["measurement"]:
                header = (0,0,WIDTH,110)
                image.paste(self.still[name].crop(header),header[:2],self.type_masks[name].crop(header))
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
            self.draw_flat_joins(image,p["joins"])
            gold=self.chart(name,"f3a")
        else:
            image=self.raw("f3a").copy()
            self.draw_flat_joins(image,1)
            reveal(image,self.raw("f3b"),p["bed"])
            gold=self.chart(name,"f3b" if p["bed"]>=1 else "f3a")
        title = "f3a" if name == "f3b" and p["bed"] < 1 else name
        return self.finish(title,image,gold=gold)

    def draw_flat_joins(self,image,progress):
        for i,edge in enumerate(self.flat_joins):
            amount = min(1,max(0,progress*len(self.flat_joins)-i))
            if amount:
                layer = Image.new("RGBA",SIZE)
                draw = ImageDraw.Draw(layer)
                stroke(draw,edge,1,"ink",9)
                stroke(draw,edge,1,"text",5)
                mask = Image.new("L",SIZE)
                ImageDraw.Draw(mask).line(path_at(edge,amount)[0],fill=255,width=12)
                image.paste(layer,(0,0),ImageChops.multiply(mask,layer.getchannel("A")))

    @cached_property
    def flat_joins(self):
        with np.load(SOURCE/"v317/lmoeenaive.npz") as mesh:
            faces=mesh["F"]
            edges=np.unique(np.sort(np.concatenate((faces[:,[0,1]],faces[:,[1,2]],
                                                   faces[:,[0,2]])),axis=1),axis=0)
            xyz=mesh["V"][edges]
        vertical_scale=PLACE["lmoeenaive"]["sea"]/1000
        flat = xyz[np.all(np.isclose(xyz[:,:,2],-3.6),axis=1)]
        screen = project(flat[:,:,:2].reshape(-1,2),"lmoeenaive","OBLIQUE",
                         flat[:,:,2].ravel()*vertical_scale).reshape(-1,2,2)
        across = (screen[:,:,1].min(1)<525)&(screen[:,:,1].max(1)>620)
        reach = (screen[:,:,0].mean(1)>135)&(screen[:,:,0].mean(1)<1275)
        candidates = sorted(screen[across & reach],key=lambda edge:edge[:,0].mean())
        positions = np.linspace(candidates[0][:,0].mean(),candidates[-1][:,0].mean(),9)
        indices = [min(range(len(candidates)),key=lambda i:abs(candidates[i][:,0].mean()-x))
                   for x in positions]
        return [candidates[i] for i in dict.fromkeys(indices)]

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
        image = self.finish("f1",image)
        bend_ring(ImageDraw.Draw(image),*self.approved_data("f1")["mark"]["bend"][:2])
        return image

    def confidence(self,p):
        image=blend(self.raw("f1"),self.raw("f4"),p["support"])
        labels=Image.new("RGBA",SIZE)
        reveal(labels,self.chart("f4","f4"),p["green"])
        draw=ImageDraw.Draw(labels)
        key=Image.new("RGBA",SIZE)
        confidence_scale(ImageDraw.Draw(key))
        x,y,_=self.approved_data("f4")["mark"]["bend"]
        bend_ring(draw,x,y)
        if p["support"] < 1:
            image = self.finish("f1",image,gold=self.chart("f1","f1"))
            bend_ring(ImageDraw.Draw(image),x,y)
            return image
        image=self.finish("f4",image,gold=labels)
        if p["fade"]:
            key.putalpha(key.getchannel("A").point(lambda a: round(a*p["fade"])))
            paste(image,key)
        return image

    @cached_property
    def hand_geometry(self):
        with contextlib.chdir(self.assets):
            crosses,hops=self.port.hand_geometry()
        crosses=sorted(crosses,key=lambda p:(p[0],p[1]))
        arrows=[self.port.hand_arrow(a,b)/2 for a,b in zip(hops,hops[1:])]
        return np.asarray(crosses)/2,np.asarray(hops)/2,arrows

    def hand_mask(self, cross, hop):
        mask = Image.new("L", SIZE)
        draw = ImageDraw.Draw(mask)
        crosses, positions, arrows=self.hand_geometry
        for i,(x,y) in enumerate(crosses):
            progress = min(1, max(0, cross*len(crosses)-i))
            if progress:
                radius = 19*progress
                draw.rectangle((x-radius,y-radius,x+radius,y+radius), fill=255)
        for i,(x,y) in enumerate(positions):
            progress = min(1, max(0, hop*len(positions)-i))
            if not progress:
                continue
            draw.ellipse((x-29,y-29,x+29,y+29), fill=255)
            if i < len(arrows):
                path,end,tangent = path_at(arrows[i],progress)
                unit = tangent/np.linalg.norm(tangent)
                path.append(tuple(end+unit*(14*progress)))
                draw.line(path, fill=255, width=42, joint="curve")
        return mask

    @cached_property
    def bare_hand_chart(self):
        base = self.plate("hand-chart").copy()
        self.port.dots(ImageDraw.Draw(base),self.metadata("hand-chart"),cam="BEND",few=0)
        image = self.still["f5b"].copy()
        image.paste(self.finish("f5b",base),(0,0),self.hand_mask(1,1))
        return image

    def manual(self,p):
        image = self.bare_hand_chart.copy()
        image.paste(self.still["f5b"],(0,0),self.hand_mask(p["cross"],p["hop"]))
        return image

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
            dimension(marker,(1490,keel,bottom),1,cap=23)
            edge = round(keel+(bottom-keel)*p["keel"]+4)
            image.paste(marker.crop((0,0,WIDTH,edge)),(0,0))
        return self.finish("f5",image)

    def departure(self,p):
        chart, rebuilt = self.departure_plates
        upper, bed = chart.copy(), chart.copy()
        reveal(bed,rebuilt,p["open"])
        track = self.departure_track("PAIR")
        track.draw(upper,1)
        track.draw(bed,p["ship"])
        draw = ImageDraw.Draw(upper)
        self.port.closed(draw,"PAIR")
        if p["chart"]:
            self.port.pill(draw,1130,716,"By the chart",C["gap"],C["text"],36)
        if p["open"]*WIDTH >= 1130:
            self.port.pill(ImageDraw.Draw(bed),1130,716,"Rebuilt seabed",C["go"],C["text"],36)
        image = Image.new("RGB",SIZE)
        image.paste(upper.crop((0,216,WIDTH,816)),(0,0))
        image.paste(bed.crop((0,336,WIDTH,816)),(0,600))
        draw = ImageDraw.Draw(image)
        draw.rectangle((0,596,WIDTH,604),fill=C["text"])
        shade(image,20,130,.72)
        tide = f"Tide +{self.port.J['level_m']/FT:.1f} ft"
        self.port.pill(ImageDraw.Draw(image),1560,47,tide,C["curve"],C["ink"],30)
        header = (0,0,720,125)
        image.paste(self.still["f6"].crop(header),header[:2],self.type_masks["f6"].crop(header))
        return image

    @cached_property
    def departure_plates(self):
        chart = self.port_base("pair-breaks","PAIR").copy()
        bed = self.port_base("pair-open","PAIR").copy()
        # Isolate the side branch above its junction with the first crossing.
        box = (765,488,835,550)
        creek = self.closure_mask("pair",box).copy()
        ImageDraw.Draw(creek).polygon([(0,35),(16,58),(16,62),(0,62)],fill=0)
        quiet = self.port_base("pair-muted","PAIR").crop(box)
        for state in (chart,bed):
            state.paste(quiet,box[:2],creek)
        return chart,bed

    @cached_property
    def chart_viewer_off(self):
        return load(self.cards/"out/open-off.png")

    def chart_viewer(self,p):
        return self.still["open"] if p["restore"] or p["on"] and not p["off"] else self.chart_viewer_off

    def methods(self,p):
        if not p["tiles"]:
            return self.section("cut",dict(section=1,bed=1,ruler=1,measurement=1))
        return method_tiles(self.still["met"],.18+p["tiles"]*4.17)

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
            "f6": self.departure, "open": self.chart_viewer, "get": self.outputs, "met": self.methods,
        }
        return render[name](p) if name in render else self.still[name]
