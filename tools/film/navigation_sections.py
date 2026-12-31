"""Sections drawn from the same pinned profiles as their approved cards."""
from functools import cached_property

import numpy as np
from PIL import Image, ImageDraw

import section as sec
from style import C, FT

SPECS = {
    "p1": ("lituya", "lituya.p1", [(2744,5971), (2540,5440), (2499,5333)]),
    "l6": ("lituya", "lituya.l6", [(7188, 5150), (7191, 5271), (7184, 5605), (7230, 6397), (7293, 6713), (7256, 6938), (7262, 7035)]),
    "p2": ("lituya", "lituyanaive", [(4228,4803), (4580,4991), (4437,5445),
                                      (4483,5952), (4500,6150)]),
    "cut": ("lmoee", "lmoeenaive", [(3600,4500), (3600,5350)]),
}

def reveal(image, layer, progress, start=0):
    """Lay down a complete feature from its starting end to its far end."""
    if progress <= 0:
        return
    if progress >= 1:
        image.paste(layer, (0, 0), layer.getchannel("A") if layer.mode == "RGBA" else None)
        return
    edge = max(start+1, round(start+(layer.width-start)*progress))
    part = layer.crop((start, 0, edge, layer.height))
    image.paste(part, (start, 0), part.getchannel("A") if part.mode == "RGBA" else None)


class Section:
    def __init__(self, root, shot):
        place, comparison, points = SPECS[shot]
        self.shot = shot
        files = [root/f"{place}.chart", root/f"{comparison}.surface.glb", root/f"{place}.surface.glb"]
        self.data = sec.profile_data(*files, points)

    @cached_property
    def shelf_edge(self):
        isobaths, _, points, offsets, *_, x, y, _, _ = self.data
        distance = min(offset+distance
                       for a,b,offset in zip(points,points[1:],offsets)
                       for distance,depth in sec.crossings(isobaths,a,b) if round(depth/FT) == 60)
        return round(x(distance)/2)

    @cached_property
    def layers(self):
        I, spots, q, off, s, a, b, length, X, Y, on, red = self.data
        blank = sec.grad(0, Y(0), C["sky0"], C["sky1"])
        sea = sec.grad(Y(0), sec.H, sec.DEPTH[2][1], sec.DEPTH[5][1])
        blank.paste(sea.crop((0, 520, sec.W, sec.H)), (0, 520))
        shore = sec.below(on).crop((0, 0, sec.W, 520))
        blank.paste(C["sand0"], (0, 0, sec.W, 520), shore)
        ImageDraw.Draw(blank).line(((0, 520), (sec.W, 520)), fill=C["text"], width=6)
        raw = Image.new("RGBA", blank.size)
        fixed = Image.new("RGBA", blank.size)
        e = 60*length/sec.W
        sec.marks(ImageDraw.Draw(fixed), I, q, off, spots, X, Y, 220,
                  bed=lambda d: (Y(np.interp(d+e, s, b))-Y(np.interp(d-e, s, b)))/120)
        white = self.ground(blank, on)
        original = self.ground(blank, red)
        diff = Image.new("L", blank.size)
        ImageDraw.Draw(diff).polygon(red+on[::-1], fill=110)
        white.paste(C["closed"], (0, 0, sec.W, sec.H), diff)
        for image in (white, original):
            sec.dash(ImageDraw.Draw(image), red, C["without"], 13)
        j = int(np.abs(a-b).argmax())
        options = {
            "p1": ("Without the rule", "With the rule", .2, 130, -190),
            "l6": ("Without the rule", "With the rule", .42, 40, -170),
            "p2": ("Straight between charted depths", "Rebuilt", .35, 40, -170),
            "cut": ("Flat triangles", "Channel bed", .2, 40, -170),
        }
        red_label, white_label, fraction, dx, dy = options[self.shot]
        red_tag, white_tag = raw.copy(), raw.copy()
        sec.tag(ImageDraw.Draw(red_tag), X(s[j])+70, Y(a[j])+(60 if a[j]>b[j] else -130),
                red_label, C["closed"])
        jx = int(len(s)*fraction)
        sec.tag(ImageDraw.Draw(white_tag), X(s[jx])+dx, Y(b[jx])+dy,
                white_label, C["text"], C["ink"])
        plain_white = self.ground(blank, on)
        for image in (plain_white, white):
            ImageDraw.Draw(image).line(on, fill=C["text"], width=15, joint="curve")
        result = (blank, original, plain_white, white, fixed, red_tag, white_tag)
        return [image.resize((1920,1080), Image.Resampling.LANCZOS) for image in result]

    @staticmethod
    def ground(base, profile):
        image = base.copy()
        ground = sec.scene(520., profile, sec.H)
        image.paste(ground, (0,0), sec.below(profile))
        return image

    def frame(self, red, white, ruler=0, shelf=0, measurement=False):
        sky, original, corrected, both, marks, red_tag, white_tag = self.layers
        if self.shot == "p1":
            image = sky.copy()
            edge = self.shelf_edge
            reveal(image, corrected, (edge*shelf+(corrected.width-edge)*white)/corrected.width)
            _,_,_,_,s,a,b,_,X,_,_,_=self.data
            relevant=np.flatnonzero(np.abs(a-b)>.10)
            start=round(X(s[relevant[0]])/2)
            reveal(image, both, red, max(0,start-8))
        else:
            image = original.copy()
            reveal(image, both, white)
        image.paste(marks, (0,0), marks)
        if red >= .82 or self.shot != "p1":
            image.paste(red_tag, (0,0), red_tag)
        if white >= .7:
            image.paste(white_tag, (0,0), white_tag)
        if ruler > 0:
            self.dimension(image, ruler, measurement)
        return image

    def dimension(self, image, fraction, measurement):
        _, _, _, _, s, a, b, _, X, Y, _, _ = self.data
        j = int(np.abs(a-b).argmax())
        x, top, bottom = X(s[j])/2, Y(a[j])/2, Y(b[j])/2
        ruler = Image.new("RGBA", image.size)
        draw = ImageDraw.Draw(ruler)
        draw.line((x,top,x,bottom), fill=C["ink"], width=6)
        draw.line((x,top,x,bottom), fill=C["text"], width=3)
        for y in (top,bottom):
            draw.line((x-8,y,x+8,y),fill=C["text"],width=3)
        strip = ruler.crop((0,0,image.width,min(image.height,round(top+(bottom-top)*fraction+2))))
        image.paste(strip,(0,0),strip)
        if measurement:
            ImageDraw.Draw(image).text((x+12,(top+bottom)/2), f"{abs(b[j]-a[j])/FT:.0f} ft",
                                      font=sec.f(28), anchor="lm", fill=C["text"],
                                      stroke_width=2, stroke_fill=C["ink"])
