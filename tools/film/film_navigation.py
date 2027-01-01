"""Titles, quotes and the cut of the navigation film (#259).

film_navigation.py clip NAME ... : one scene from its frames to clips/NAME.mp4
film_navigation.py film OUT.mp4  : all scenes in ORDER, each running on into the next one
Run from the directory with the frames (world.py, shot_*.py) and met.png (methods.py still).
"""
import os

US5LMOEE = 'Louisiana  •  NOAA ENC US5LMOEE'
PORT = 'Cooper River  •  US5SC1MO, US5SC1LO'
TITLES = dict(
    open=[
        (0, 5.4, 'Can this ship leave port?', 'The chart closes the river. The ship needs 24.5 ft of charted depth.', PORT),
        (5.4, 9.3, 'The chart says no', 'The depth area starts at 18 ft. The next charted line is 30 ft.', PORT),
        (9.3, 13.2, 'Leadline: a new layer for your chart', 'It rebuilds the seabed between the charted depths, contour by contour.', PORT),
        (13.2, 99, 'And the red part opens', 'The deep water was there all along. The banks stay closed.', PORT)],
    strait=[
        (0, 4.1, 'One wide depth area closes a strait', 'It runs from 18 to 300 ft. The chart check takes the 18.', 'Favorite Channel, Alaska  •  US4AK5RJ'),
        (4.1, 99, 'Its own depths open it again', 'From the deep axis out to 30 ft. The shallow edges stay red.', 'Favorite Channel, Alaska  •  US4AK5RJ')],
    hand=[
        (0, 8.3, 'Today an officer does this by hand', 'Cross out the shallow depths. Hop along the deep ones.', PORT),
        (8.3, 99, 'Leadline draws the whole bed', 'How does it know what lies between the numbers?', PORT)],
    ship=[
        (0, 20.3, 'So the ship goes', 'Its recorded track, 16 July 2024, over the rebuilt seabed.', 'AIS: MarineCadastre'),
        (20.3, 28.9, 'What is under the keel?', 'Ship, water and seabed at one true scale.', 'NOAA CO-OPS 8664022'),
        (28.9, 32.1, 'The tide adds 3.4 ft', 'The chart still counts from low water.', 'NOAA CO-OPS 8664022'),
        (32.1, 38.3, 'The charted depth itself is 30 ft', 'The rebuilt bed passes exactly through it.', 'NOAA CO-OPS 8664022'),
        (38.3, 46.3, 'And how sure are we here?', 'Green: close to charted depths. Towards red: filled in between them.', PORT),
        (46.3, 99, 'Back to the chart', 'The same port, with the seabed in it.', PORT)],
    duo=[(0, 99, 'Same ship. Same tide. Same chart.', 'Above, the chart as it is. Below, the chart with the rebuilt seabed.', PORT)],
    river=[
        (0, 3.3, 'What lies between the charted depths?', 'A river channel in Louisiana. A few lines, a few numbers, nothing in between.', US5LMOEE),
        (3.3, 10.2, 'The simplest answer: flat triangles', 'Join every charted number to its neighbours. Gold is the chart. It never moves.', US5LMOEE),
        (10.2, 14.3, 'The triangles build a shelf across the river', 'They run from bank to bank at 12 ft and cut the channel in two.', US5LMOEE),
        (14.3, 17.5, 'But the chart has deep water on both sides', '19 ft here, 17 ft there. Same river.', US5LMOEE),
        (17.5, 20.9, 'So Leadline looks for the deep axis', 'The line along the middle of the channel, from one charted depth to the other.', US5LMOEE),
        (20.9, 24.9, 'Insert one vertex. Let the sheet settle.', 'The new point sinks, the surface around it follows. The charted points hold it.', US5LMOEE),
        (24.9, 32.8, 'Then the next one, and the next', 'The bed deepens along the axis. White depth contours are cut from it live.', US5LMOEE),
        (32.8, 36, 'The river has its bed back', 'Every charted number and line is exactly where it was.', US5LMOEE),
        (36, 43.4, 'The same chart, two surfaces', 'Same camera. Only the surface between the charted depths is different.', US5LMOEE),
        (43.4, 53.6, 'Cut it across', 'Red is the depth that flat triangles lose.', US5LMOEE),
        (53.6, 61.4, 'How far can you trust it?', 'Green stands on charted depths. Towards red, Leadline is filling in between them.', US5LMOEE),
        (61.4, 99, 'Along the rebuilt channel', 'Chart in gold, computed depth contours in white.', US5LMOEE)],
    sheet=[
        (0, 1.5, 'Why does the sheet settle like that?', 'Four charted depths, nothing between them.', 'Smith & Wessel 1990'),
        (1.5, 6.1, 'Flat triangles fold', 'The fold depends on how the triangles happen to lie.', 'Smith & Wessel 1990'),
        (6.1, 99, 'An elastic sheet bends', 'The same four depths, held in place. The bed between them is smooth.', 'Smith & Wessel 1990')],
    bay=[
        (0, 5.0, 'Where does the shape come from?', 'From published laws of the seabed. One bay in Alaska shows them.', 'Lituya Bay  •  US5AK1NB'),
        (5.0, 12.0, 'Steep off a headland, gentle in a bay', 'The same distance from the shore: 1,114 ft.', 'Munk & Traylor 1947'),
        (12.0, 18.5, 'Steep near the shore, level farther out', 'The bed bends down to the charted depths. Straight joins stay too shallow.', 'Dean 1991'),
        (18.5, 24.6, 'The bottom runs along the shore', 'A loop that nobody measured goes away.', 'Merwade et al. 2006'),
        (24.6, 31.0, 'No false trough', 'Past the edge of a shelf the bottom keeps going down.', 'Fritsch & Carlson 1980'),
        (31.0, 37.6, 'No invented pit', 'No charted depth, no hollow.', 'Jacobson et al. 2012'),
        (37.6, 44.3, 'Together they give the landforms', 'The deep axis of the bay, a bank, a pit.', 'Favalli & Pareschi 2004'),
        (44.3, 99, 'Lower the water by 120 ft', 'The new shoreline is the 120 ft contour. Any depth can be drawn this way.', 'Lituya Bay  •  US5AK1NB')],
)

# words of navigators; sources in NAVIGATION_SCREENPLAY.md
QUOTES = dict(
    open=[(6.2, 9.3, 'You cannot keep 15 m contour, everything will be blue.', 'Second officer, LNG tanker')],
    strait=[(.8, 4.4, 'Conservative shallow-water portrayal in otherwise navigable waters.', 'Capt. R. Sharma')],
    hand=[(1.2, 8.2, 'The mariner has to draw more or less 50 NM of lines.', 'E. Caroletti')],
    ship=[(25.3, 31.9, 'I am always working outside of what it defines as the safe waters, especially in tidal ports.', 'Chief officer, cruise ship'),
          (40.9, 46.1, 'You should not rely on these chartered depths.', 'Master, product tanker')],
)

PILL = dict(duo=('Closed by the chart', 'Open on the rebuilt seabed'), four=('Depth contours', 'Seabed in relief', 'Confidence', 'Where this ship can go'))
TITLES.update(
    methods=[(0, 99, 'Deterministic methods only. No AI inside.', 'Fifteen published methods. The same chart always gives the same seabed.', None)],
    layer=[(0, 7.4, 'It opens on top of your chart', 'The NOAA chart in OpenCPN. The Leadline layer goes on and off.', 'OpenCPN 5.12.4'),
           (7.4, 99, 'It travels as a chart', 'Export in S-57 for the systems of today, in S-101 for S-100.', 'OpenCPN 5.12.4')],
    four=[(0, 99, 'What you get', 'One chart in. Four layers out.', PORT)],
    sources=[(0, 99, 'Leadline: a new layer for your chart', 'Made from public charts and published methods.', None)])
ORDER = ['open', 'strait', 'hand', 'river', 'sheet', 'bay', 'methods', 'ship', 'duo', 'layer', 'four', 'sources']
DIRS = dict(ship='ship2')
JOIN = .8       # one scene runs on into the next for this long, seconds
CREDITS = [('Charts', 'NOAA ENC US5SC1LO, US5SC1MO, US4AK5RJ, US5LMOEE, US5AK1NB'), ('Tide', 'NOAA CO-OPS predictions, station 8664022'),
           ('Ship tracks', 'AIS, MarineCadastre, NOAA Office for Coastal Management'), ('Land', 'USGS 3D Elevation Program'),
           ('Elastic sheet', 'Smith & Wessel, Geophysics 55, 1990'), ('No false trough', 'Fritsch & Carlson, SIAM J. Numer. Anal. 17, 1980'),
           ('Shore profile', 'Dean, J. Coastal Research 7, 1991'), ('Headland and bay', 'Munk & Traylor, J. Geology 55, 1947'),
           ('Along the shore', 'Merwade, Maidment & Goff, J. Hydrology 331, 2006'), ('Channel bed', 'Prasad, Image and Vision Computing 25, 2007'),
           ('Deep axis', 'Favalli & Pareschi, J. Geophysical Research 109, 2004'), ('No invented pit', 'Jacobson, Weinkauf & Sorkine, Computer Graphics Forum 31, 2012')]


def main():

    import subprocess
    import sys
    from concurrent.futures import ThreadPoolExecutor

    from PIL import Image, ImageDraw, ImageFilter

    import titles as tt
    from titles import BAR, FPS, H, W, compose, ease, font, header, pill, rgb
    still = {}

    def duo(t):
        """Two strips of one camera: the closed chart comes in above the open one."""
        i = min(int(t * FPS), 479)
        a, b = (compose(f'duo{k}/{i:05d}.jpg', t) for k in 'AB')
        u = ease(t, 1., 2.2)
        mid, half = BAR + (H - BAR) // 2, (H - BAR) // 2
        cb = round(H / 2 + u * (mid + half / 2 - H / 2))
        im = Image.new('RGBA', (W, H), rgb('land'))
        im.paste(b, (0, cb - H // 2))
        yb = round(BAR + u * half)                       # the lower edge of the strip that comes in
        if u > 0:
            im.paste(a.crop((0, H // 2 - half // 2, W, H // 2 + half // 2)), (0, yb - half))
            ImageDraw.Draw(im).rectangle((0, yb - 3, W, yb + 3), fill=rgb('bar'))
            s = ease(t, 2.2, 2.8)
            pill(im, 40, yb - 76, PILL['duo'][0], 'blocker', s)
            pill(im, 40, H - 76, PILL['duo'][1], 'open', s)
        header(im, t, TITLES['duo'])
        return im.convert('RGB')

    def methods(t):
        m = still.setdefault('m', Image.open('met.png').convert('RGB'))
        im = Image.new('RGB', (W, H), rgb('bar')[:3])
        for k in range(15):
            x, y = 75 + k % 5 * 358, 132 + k // 5 * 310
            box = (x, y, x + 338, y + 290)
            im.paste(Image.blend(im.crop(box), m.crop(box), ease(t, .5 + k * .24, .9 + k * .24)), box)
        im = im.convert('RGBA')
        header(im, t, TITLES['methods'])
        return im.convert('RGB')

    def layer(t):
        g = HERE + '/../../gates/259_film/opencpn/'
        a, b = (still.setdefault(n, Image.open(g + n + '.png').convert('RGB').crop((0, 0, 1626, 820)).resize((W, H - BAR), Image.LANCZOS)) for n in ('off', 'on'))
        x = int(W * ease(t, 2.6, 4.4))
        im = Image.new('RGBA', (W, H))
        im.paste(a, (0, BAR))
        im.paste(b.crop((0, 0, x, H - BAR)), (0, BAR))
        if 0 < x < W:
            ImageDraw.Draw(im).line((x, BAR, x, H), fill=rgb('bar'), width=6)
        pill(im, 40, H - 84, 'Chart alone', 'contour', 1 - ease(t, 2.4, 2.8))
        pill(im, 40, H - 84, 'Chart and the Leadline layer', 'open', ease(t, 4.3, 4.8))
        s = ease(t, 7.6, 8.1)
        pill(im, W - 320, H - 84, 'S-57', 'ink', s, 'r')
        pill(im, W - 40, H - 84, 'S-101 (S-100)', 'ink', s, 'r')
        header(im, t, TITLES['layer'])
        return im.convert('RGB')

    def four(t):
        im = Image.new('RGBA', (W, H), rgb('bar'))
        i = min(int(t * FPS), 209)
        hh = (H - BAR) // 2
        for k in range(4):
            q = compose(f'four{k}/{i:05d}.jpg', t).resize((W // 2, H // 2), Image.LANCZOS)
            q = q.crop((0, (H // 2 - hh) // 2, W // 2, (H // 2 - hh) // 2 + hh))
            s = ease(t, .2 + .5 * k, .7 + .5 * k)
            x, y = k % 2 * (W // 2), BAR + k // 2 * hh
            im.paste(Image.blend(Image.new('RGB', q.size, rgb('bar')[:3]), q.convert('RGB'), s), (x, y))
            pill(im, x + 30, y + hh - 76, PILL['four'][k], 'ink', s)
        d = ImageDraw.Draw(im)
        d.rectangle((W // 2 - 3, BAR, W // 2 + 2, H), fill=rgb('bar'))
        d.rectangle((0, BAR + hh - 3, W, BAR + hh + 2), fill=rgb('bar'))
        header(im, t, TITLES['four'])
        return im.convert('RGB')

    def sources(t):
        if 's' not in still:
            b = compose('duoB/00000.jpg', 0).filter(ImageFilter.GaussianBlur(14))
            b = Image.blend(b, Image.new('RGB', b.size, rgb('bar')[:3]), .86)
            d = ImageDraw.Draw(b)
            for k, (a, c) in enumerate(CREDITS):
                x, y = (90, 180 + k * 70)
                d.text((x, y), a, font=font(32), fill=rgb('ink'))
                d.text((x + 380, y), c, font=font(32, 'Regular'), fill=rgb('soft'))
            still['s'] = b
        im = still['s'].convert('RGBA')
        header(im, t, TITLES['sources'])
        return im.convert('RGB')

    made = dict(duo=(duo, 16.), methods=(methods, 10.), layer=(layer, 12.), four=(four, 9.), sources=(sources, 9.))

    def clip(n):
        os.makedirs('clips', exist_ok=True)
        if n not in made:
            return tt.film(DIRS.get(n, n), f'clips/{n}.mp4', TITLES[n], quotes=QUOTES.get(n, ()))
        f, end = made[n]
        f(0.)
        p = tt.encoder(f'clips/{n}.mp4')
        with ThreadPoolExecutor(8) as ex:
            for s in range(0, int(end * FPS), 64):
                for b in ex.map(lambda i: f(i / FPS).tobytes(), range(s, min(s + 64, int(end * FPS)))):
                    p.stdin.write(b)
        p.stdin.close()
        assert p.wait() == 0
        print(n, end, 's')

    if sys.argv[1] == 'still':
        made[sys.argv[2]][0](float(sys.argv[3])).save(sys.argv[4])
    elif sys.argv[1] == 'clip':
        for n in sys.argv[2:]:
            clip(n)
    else:
        L = [float(subprocess.check_output(['ffprobe', '-v', 'error', '-show_entries', 'format=duration', '-of', 'csv=p=0', f'clips/{n}.mp4'])) for n in ORDER]
        g, at, last = [], 0., '0:v'
        for k in range(1, len(ORDER)):
            at += L[k - 1] - JOIN
            g.append(f'[{last}][{k}:v]xfade=transition=fade:duration={JOIN}:offset={at:.4f}[v{k}]')
            last = f'v{k}'
        inp = [a for n in ORDER for a in ('-i', f'clips/{n}.mp4')]
        subprocess.check_call(['ffmpeg', '-y', '-v', 'error', *inp, '-filter_complex', ';'.join(g), '-map', f'[{last}]', '-c:v', 'libx264', '-preset', 'slow',
                               '-crf', '17', '-pix_fmt', 'yuv420p', '-movflags', '+faststart', '-an', sys.argv[2]])
        t = 0.
        for n, l in zip(ORDER, L):
            print(f'{int(t // 60)}:{t % 60:04.1f}  {n}')
            t += l - JOIN


HERE = os.path.dirname(os.path.abspath(__file__))
if __name__ == '__main__':
    main()
