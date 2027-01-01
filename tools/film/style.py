"""The look of the films (#259). Approved by the author on the frames of Favorite Channel and Rudyerd Bay, 2026-12-31.
Every colour, font, camera and vertical scale lives here; shot scripts hold none of their own."""
FONT = '/usr/share/fonts/truetype/lato/Lato-{}.ttf'
C = dict(red='#a8160f', red_dark='#98170f', red_light='#b01d15', open='#1d5f78', track='#ffc400', track_cream='#f3d7a9', iso='#ffffff', charted='#ffc94d',
         shore='#fff6dd', table='#16212b', side='#2a3640', rock='#7f7a70',
         green='#3f9d5a', amber='#e0a63a', assumed='#c4473a',
         text='#ffffff', text2='#dfe9ec', text3='#c9d6da', closed='#e5483c', ink='#1b1206', shade='#07121b',
         sand='#d9cfa6', hull='#22303b', boot='#8c2f28', house='#eef1ef', funnel='#d98e2b', hatchway='#8fa1a8', curve='#8fc3d6', sky0='#263a4a', sky1='#7896a4', blank='#1c4256', without='#ff5a4a', water='#2f8fb8', sand0='#e2d7ae', sand1='#8f8466', label='#ffe3a0', axis='#ff7a2f',
         go='#1f78c8', go_light='#58a8e6', nogo='#7a4a40', gap='#e8250f', gap_lit='#c40a00')
CONF = [(0, '#b8402f'), (.3, '#d9793a'), (.55, '#e6b84a'), (.8, '#8fb35a'), (1, '#3f9d5a')]  # one unbroken scale: no edge between the zones (author, 2026-12-31)
FT = .3048
DEPTH = [(0, '#f3efcf'), (.16, '#bfe3c4'), (.32, '#74c6bd'), (.5, '#3798ad'), (.68, '#24689a'), (.84, '#253f78'), (1, '#1b1f45')]
LAND = [(0, '#8d936f'), (.08, '#5d7253'), (.4, '#6f7a5f'), (.62, '#a39f8f'), (.8, '#f4f4f2')]
# charted: levels of the chart, m; ft: computed isobaths, feet; label: how far apart sounding numbers stand, px
# sea, land: vertical scale; deep: depth in metres at the dark end; k: line and lift scale; cameras: look x y, distance, azimuth, elevation
PLACE = {
    'favorite': dict(charted=[5.4, 18.2, 36.5, 54.8, 73.1, 91.4], ft=[30, 90, 150, 210, 270, 400, 500, 600, 700, 800], label=110, title='Favorite Channel, Alaska', cell='US4AK5RJ', sea=9., land=1.7, deep=260, hmax=1100, k=1., track=('F0040', .05), sun=(-72, 48),
                     cam=dict(OBLIQUE=(12000, 23300, 22., -8, 62))),
    'rudyerd': dict(charted=[5.4, 18.2, 36.5, 54.8, 73.1, 91.4], ft=[30, 90, 150, 210, 270, 400, 500, 600, 700, 800], label=110, title='Rudyerd Bay, Alaska', cell='US4AK5IP', sea=3.2, land=1.4, deep=420, hmax=1100, k=.42, track=('R0012', .028), sun=(-75, 66),
                    cam=dict(OBLIQUE=(31350, 5500, 9.4, -7, 58))),
    'cooper': dict(charted=[1.8, 3.6, 5.4, 9.1], ft=[3, 9, 15, 21, 24, 27, 33, 36, 39, 42], label=110, title='Cooper River, South Carolina', cell='US5SC1LO', sea=14., land=6., deep=17, hmax=16, k=.17, track=('C0001', .05), sun=(-72, 48),
                   cam=dict(PLAN=(2250, 5330, 4.6, 0, 89.9), OBLIQUE=(2180, 5330, 3.1, -8, 48))),
    'lituya': dict(charted=[5.4, 9.1, 18.2, 36.5, 54.8, 73.1], ft=[10, 40, 50, 80, 100, 120, 140, 160, 180, 200, 220, 240, 260, 280, 300, 320, 340, 360, 380, 400, 420, 440, 460], label=110, title='Lituya Bay, Alaska', cell='US5AK1NB', sea=5., land=2.2, deep=150, hmax=500, k=.2, track=None, sun=(150, 42),
                   cam=dict(OBLIQUE=(4250, 5050, 4.4, 172, 44), BAY=(5000, 5700, 6.6, -10, 42), HEAD=(6420, 6280, 3.2, -8, 46), CLOSE=(7330, 6560, .95, 0, 89.9))),
    'lmoee': dict(charted=[1.8, 3.6, 5.4], ft=[2, 4, 8, 10, 14, 16], label=60, title='Louisiana coast', cell='US5LMOEE', sea=20., land=6., deep=6.5, hmax=8, k=.2, track=None, sun=(-72, 58),
                  cam=dict(OBLIQUE=(3750, 4950, 3.9, -20, 52))),
}
# dot: radius of a sounding on the wide plan, px
# the way out of the port: PLAN for the opening, PAIR for both halves of the close (the whole way fits in half the height); the river runs from left (berth) to right (sea)
PLACE['cooperport']=dict(PLACE['cooper'],title='Cooper River, South Carolina',cell='US5SC1MO, US5SC1LO',ft=[30,36,42],k=.26,track=('C0001',.052),dot=3.4,cam=dict(PLAN=(2272,6378,10.97,110,89.9),PAIR=(2338,6800,12.14,110,89.9),BEND=(2290,5296,2.5,110,89.9)))
for n_ in ('lituyap8', 'lituyaall'): PLACE[n_] = PLACE['lituya']
PLACE['lmoeenaive'] = PLACE['lmoee']
PLACE['coopernaive'] = PLACE['cooper']
# The four-point sheet, two models under one camera: azimuth from the fold, elevation; plan and height: scene units per metre; ridge: radius of the line across the fold, grid: threads across; deep: metres at the dark end; sun: azimuth, elevation, strength
SHEET = dict(azimuth=66, elevation=27, lens=165, distance=62, aim=.75, apart=2.9, plan=.0042, height=.06, floor=.55, deep=46, dot=.12, post=.03,
             ridge=.028, grid=8, grid_width=.007, lift=.006, sun=(-42, 32, 4.6), sky=.45, move=1.)

# Methods sheet: azimuth, elevation and depth exaggeration for the four-point example.
METHODS_CAMERA = (38, 36, 9)
# Storyboard clarity passes in Lituya Bay.
C.update(steep='#ff7f50', gentle='#c6a2ff', mud0='#b9a483', mud1='#514039')
PLACE['lituya']['cam'].update(SHORE=(4230, 5040, 2.9, 222, 49), DROP=(5230, 6600, 4.6, -10, 52))
PLACE['lituya']['sun_of'] = dict(SHORE=(42, 52), ALONG=(0, 86), STRIKE=(0, 86))
PLACE['lituya']['cam']['ALONG'] = (2420, 4865, 3.30, 0, 90)
PLACE['lituya']['cam']['STRIKE'] = (4080, 5435, 2.20, 0, 83)
PLACE['lituya']['orthographic'] = ('ALONG', 'STRIKE')

# Authentic S-52 Day chart palette sampled from OpenCPN (gates/259_film/opencpn/off.png),
# approved by the author for Gate 2 revision on 2027-01-01.
# Flat cartographic rendering: zero drop shadows under chart layers or contours.
S52 = dict(
    land='#c9b97a',        # LANDA
    intertidal='#83b295',  # DEPIT
    depvs='#73b6ef',       # DEPVS (very shallow)
    depms='#bad5e1',       # DEPMS (medium shallow)
    depdw='#d4eaee',       # DEPDW (deep safe water)
    coast='#282828',       # COALNE (continuous shoreline around all banks, creeks, islands)
    contour='#525a5c',     # DEPCNT (charted depth-area contours)
    computed='#4e5d64',    # Leadline computed overlay contours (flat, like OpenCPN)
    safety='#1c272e',      # Emphasized safety contour
    sounding='#2b3840',    # Classic sounding numerals
    ui_bg='#fbfaf4',
    ui_ink='#172832',
    ui_soft='#4a585e',
    ui_border='#7d898c',
    nogo_fill='#d88f84',
    nogo_strong='#c94b3b',
    nogo_edge='#7d2218',
    open_edge='#1c6e4c',
    nogo_badge_bg='#fbeeed',
    open_badge_bg='#eaf6f0',
    track='#d48c00',
    track_casing='#ffffff',
)

# One world for the whole navigation film (2027-01-01): the flat chart and the 3D seabed share land, water, ink and title bar.
WORLD = dict(land='#d8d1b5', coast='#565246', depvs='#7db6e3', depms='#b8d5e5', depdw='#e2eff4', intertidal='#b4c49c', contour='#4b6a7d',
             blocker='#c8372d', track='#e08b00', haze='#f1eee2', earth0='#cdbf95', earth1='#9a8a64', mud='#c3b28a',
             gold='#ffb400', gold_ink='#5a3a00', iso='#ffffff', edge='#16384f', axis='#ff6a1f', vertex='#ffffff', naive='#e5402f', open='#1c6e4c',
             ink='#172832', soft='#4a585e', bar='#fbfaf4', water='#8fc6e6', hull='#22303b', boot='#8c2f28', house='#f4f3ee', funnel='#d98e2b', deck='#7d5a4a', hatch='#5d7382', hold='#e6dfcd')
WORLD_DEPTH = [(0, '#a9d6ea'), (.22, '#8fc8e3'), (.45, '#5ba8d1'), (.68, '#2f7fb4'), (.86, '#1d5688'), (1, '#173a63')]

# The sheet of methods in the same world: white lines on the blue of the relief, paper cards.
METHODS = dict(blank='#2f7fb4', table='#fbfaf4', side='#eceadf', shade='#ffffff', name='#172832', label='#4a585e', without='#ff8a70', curve='#a9d6ea',
               charted='#ffb400', sky0='#f1eee2', sky1='#dfe9ec', sand0='#cdbf95', sand1='#9a8a64', ink='#172832', open='#5ba8d1')
METHODS_LAND = [(0, WORLD['land']), (1, WORLD['land'])]
