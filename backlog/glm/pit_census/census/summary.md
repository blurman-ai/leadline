# Pit/overdeep census summary (clean baseline 57fd88b)

## enc_us5ny1cm_sub / canonical
- BUILD surface=canonical detail=inserted 102: coarse-topo 83, hormann-topo 0, pocket-topo 19, tension-heights nonP1 97/102, coplanar-p1 5, closedct 3/19, clamps 70/0, wall-nodes 0, height-src dean 56/coarse-p1 27/hormann 0/closed-pocket 19
- MINIMA surface=canonical inserted=102 unmatched=0 minima=1 ring=0 snd=0 neither=1 sndRangeM=596.1 ringsClosed=3
- MINEVID bits=11 n=1
- STRIPLATTICE lattice=40525 maskedLand=0 noStrip=690 noP1=0 step=25
- STRIPCAL naive n=39835 p50=-0.50 p90=4.46 p99=7.59 max=8.48 -> threshold=7.59
- STRIP surface=canonical n=39835 p50=-2.49 p90=7.94 p99=10.16 max=11.23 overThreshold=4452
- RUNGSIT sits=13898 stripJustified=101 nearSounding=6 unexplained=13791
- SCLUSTERS n=4
- SCLUSTER rank=0 n=2250 worst=11.23 mean=9.13 bbox=3332,5800..5132,7350 worstAt=4932,6450 z=18.20 lin=6.97 truth=0.0 ring=0 snd=0 neither=2250

## enc_us5ny1cm_sub / naive
- BUILD surface=naive detail=
- MINIMA surface=naive inserted=0 unmatched=0 minima=0 ring=0 snd=0 neither=0 sndRangeM=596.1 ringsClosed=3
- STRIPLATTICE lattice=40547 maskedLand=0 noStrip=690 noP1=0 step=25
- STRIPCAL naive n=39857 p50=-0.50 p90=4.46 p99=7.59 max=8.48 -> threshold=7.59
- STRIP surface=naive n=39857 p50=-0.50 p90=4.46 p99=7.59 max=8.48 overThreshold=398
- RUNGSIT sits=136 stripJustified=29 nearSounding=8 unexplained=99
- SCLUSTERS n=16
- SCLUSTER rank=0 n=373 worst=8.48 mean=7.99 bbox=2732,2425..3482,3575 worstAt=3282,2950 z=18.19 lin=9.72 truth=0.0 ring=0 snd=47 neither=326

## enc_us5ny1cm_sub / tension
- BUILD surface=tension detail=free 519, pcg 250, evidence nonP1 514/519, coplanar-p1 5, closedct 0/0, clamps 29/0, wall-nodes 0
- MINIMA surface=tension inserted=519 unmatched=0 minima=1 ring=0 snd=1 neither=0 sndRangeM=596.1 ringsClosed=3
- MINEVID bits=1 n=1
- STRIPLATTICE lattice=39131 maskedLand=0 noStrip=690 noP1=0 step=25
- STRIPCAL naive n=38441 p50=-0.41 p90=4.52 p99=7.62 max=8.48 -> threshold=7.62
- STRIP surface=tension n=38441 p50=-0.37 p90=4.11 p99=5.98 max=8.67 overThreshold=30
- RUNGSIT sits=3045 stripJustified=91 nearSounding=4 unexplained=2950
- SCLUSTERS n=5
- SCLUSTER rank=0 n=7 worst=8.67 mean=8.12 bbox=3007,2025..3057,2150 worstAt=3007,2050 z=18.55 lin=9.88 truth=0.0 ring=0 snd=7 neither=0

## GR3CFQQK / canonical
- BUILD surface=canonical detail=inserted 4096: coarse-topo 4061, hormann-topo 31, pocket-topo 4, tension-heights nonP1 4077/4096, coplanar-p1 19, closedct 1/4, clamps 43/1, wall-nodes 16000, height-src dean 4061/coarse-p1 0/hormann 31/closed-pocket 4
- MINIMA surface=canonical inserted=4096 unmatched=0 minima=1 ring=0 snd=1 neither=0 sndRangeM=1752.6 ringsClosed=115
- MINEVID bits=65 n=1
- STRIPLATTICE lattice=5543540 maskedLand=8257691 noStrip=1283061 noP1=0 step=25
- STRIPCAL naive n=4260479 p50=1.25 p90=19.97 p99=36.93 max=86.93 -> threshold=36.93
- STRIP surface=canonical n=4260479 p50=1.74 p90=20.33 p99=37.23 max=121.80 overThreshold=45421
- RUNGSIT sits=97112 stripJustified=9008 nearSounding=512 unexplained=87592
- SCLUSTERS n=76
- SCLUSTER rank=0 n=4629 worst=121.80 mean=55.16 bbox=53650,14200..57475,17975 worstAt=55450,16500 z=219.00 lin=97.20 truth=0.0 ring=0 snd=4629 neither=0
- HOLDOUT truth=GR5QQK01.chart surface=canonical n=2089 inHull=2089 meanAbs=3.51 p99=6.20 max=14.49 min=-28.24 over10=7 over20=0 under10=173
- XCLUSTERS n=6
- XCLUSTER rank=0 n=2 worst=14.49 mean=12.90 bbox=35404,47858..35444,47906 worstAt=35444,47858 z=21.39 lin=32.25 truth=6.9 ring=0 snd=2 neither=0
- HOLDOUT truth=GR5QQK08.chart surface=canonical n=2075 inHull=2075 meanAbs=4.74 p99=10.61 max=19.13 min=-26.94 over10=27 over20=0 under10=272
- XCLUSTERS n=15
- XCLUSTER rank=0 n=7 worst=19.13 mean=17.62 bbox=52524,49740..53424,49962 worstAt=52626,49948 z=20.43 lin=19.34 truth=1.3 ring=0 snd=7 neither=0

## GR3CFQQK / naive
- BUILD surface=naive detail=
- MINIMA surface=naive inserted=0 unmatched=0 minima=0 ring=0 snd=0 neither=0 sndRangeM=1752.6 ringsClosed=115
- STRIPLATTICE lattice=5542748 maskedLand=8258483 noStrip=1283016 noP1=0 step=25
- STRIPCAL naive n=4259732 p50=1.26 p90=19.97 p99=36.93 max=86.93 -> threshold=36.93
- STRIP surface=naive n=4259732 p50=1.26 p90=19.97 p99=36.93 max=86.93 overThreshold=42597
- RUNGSIT sits=120825 stripJustified=11414 nearSounding=531 unexplained=108880
- SCLUSTERS n=64
- SCLUSTER rank=0 n=3464 worst=86.93 mean=50.60 bbox=53650,14200..57475,17975 worstAt=55000,15725 z=199.74 lin=112.81 truth=0.0 ring=0 snd=3464 neither=0
- HOLDOUT truth=GR5QQK01.chart surface=naive n=2089 inHull=2089 meanAbs=3.68 p99=6.20 max=14.49 min=-28.24 over10=7 over20=0 under10=192
- XCLUSTERS n=6
- XCLUSTER rank=0 n=2 worst=14.49 mean=12.90 bbox=35404,47858..35444,47906 worstAt=35444,47858 z=21.39 lin=32.25 truth=6.9 ring=0 snd=2 neither=0
- HOLDOUT truth=GR5QQK08.chart surface=naive n=2075 inHull=2075 meanAbs=4.93 p99=10.61 max=18.70 min=-26.94 over10=26 over20=0 under10=288
- XCLUSTERS n=15
- XCLUSTER rank=0 n=7 worst=18.70 mean=17.36 bbox=52524,49740..53424,49962 worstAt=52626,49948 z=20.00 lin=19.34 truth=1.3 ring=0 snd=7 neither=0

## GR3CFQQK / tension
- BUILD surface=tension detail=free 31840, pcg 250, evidence nonP1 31556/31840, coplanar-p1 284, closedct 1/1, clamps 335/9, wall-nodes 16000
- MINIMA surface=tension inserted=31840 unmatched=0 minima=8 ring=0 snd=8 neither=0 sndRangeM=1752.6 ringsClosed=115
- MINEVID bits=1 n=8
- STRIPLATTICE lattice=5552611 maskedLand=8248620 noStrip=1286634 noP1=0 step=25
- STRIPCAL naive n=4265977 p50=1.25 p90=19.95 p99=36.93 max=86.93 -> threshold=36.93
- STRIP surface=tension n=4265977 p50=1.97 p90=22.05 p99=39.21 max=118.62 overThreshold=58693
- RUNGSIT sits=34158 stripJustified=5929 nearSounding=476 unexplained=27753
- SCLUSTERS n=83
- SCLUSTER rank=0 n=250 worst=118.62 mean=77.37 bbox=25250,13225..25700,13800 worstAt=25650,13425 z=274.25 lin=155.63 truth=0.0 ring=250 snd=0 neither=0
- HOLDOUT truth=GR5QQK01.chart surface=tension n=2089 inHull=2089 meanAbs=3.19 p99=6.20 max=17.01 min=-28.24 over10=7 over20=0 under10=136
- XCLUSTERS n=6
- XCLUSTER rank=0 n=2 worst=17.01 mean=15.53 bbox=35404,47858..35444,47906 worstAt=35404,47906 z=39.01 lin=35.08 truth=22.0 ring=0 snd=2 neither=0
- HOLDOUT truth=GR5QQK08.chart surface=tension n=2075 inHull=2075 meanAbs=4.48 p99=10.92 max=18.88 min=-26.94 over10=29 over20=0 under10=238
- XCLUSTERS n=15
- XCLUSTER rank=0 n=7 worst=18.88 mean=17.44 bbox=52524,49740..53424,49962 worstAt=53224,49741 z=20.18 lin=18.35 truth=1.3 ring=0 snd=7 neither=0

## GR4APP12 / canonical
- BUILD surface=canonical detail=inserted 4096: coarse-topo 4065, hormann-topo 31, pocket-topo 0, tension-heights nonP1 4085/4096, coplanar-p1 11, closedct 0/0, clamps 7/0, wall-nodes 14711, height-src dean 4065/coarse-p1 0/hormann 31/closed-pocket 0
- MINIMA surface=canonical inserted=4096 unmatched=0 minima=3 ring=0 snd=2 neither=1 sndRangeM=757.0 ringsClosed=68
- MINEVID bits=33 n=1
- MINEVID bits=65 n=2
- STRIPLATTICE lattice=2921068 maskedLand=230837 noStrip=655803 noP1=0 step=25
- STRIPCAL naive n=2265265 p50=3.78 p90=72.18 p99=173.09 max=222.21 -> threshold=173.09
- STRIP surface=canonical n=2265265 p50=5.43 p90=71.98 p99=173.09 max=222.21 overThreshold=22652
- RUNGSIT sits=38990 stripJustified=232 nearSounding=194 unexplained=38564
- SCLUSTERS n=3
- SCLUSTER rank=0 n=18535 worst=222.21 mean=195.30 bbox=32300,250..36200,5375 worstAt=34575,325 z=469.66 lin=247.45 truth=0.0 ring=0 snd=3003 neither=15532
- HOLDOUT truth=GR5V6K02.chart surface=canonical n=294 inHull=294 meanAbs=2.89 p99=10.58 max=16.95 min=-17.27 over10=4 over20=0 under10=8
- XCLUSTERS n=2
- XCLUSTER rank=0 n=3 worst=16.95 mean=13.59 bbox=3998,11656..4151,11774 worstAt=4008,11656 z=41.95 lin=42.02 truth=25.0 ring=0 snd=3 neither=0
- HOLDOUT truth=GR5V6K03.chart surface=canonical n=1794 inHull=1794 meanAbs=5.43 p99=17.46 max=38.14 min=-45.71 over10=61 over20=8 under10=240
- XCLUSTERS n=28
- XCLUSTER rank=0 n=4 worst=38.14 mean=18.24 bbox=19013,21664..19322,22208 worstAt=19322,21712 z=89.14 lin=89.74 truth=51.0 ring=0 snd=4 neither=0

## GR4APP12 / naive
- BUILD surface=naive detail=
- MINIMA surface=naive inserted=0 unmatched=0 minima=0 ring=0 snd=0 neither=0 sndRangeM=757.0 ringsClosed=68
- STRIPLATTICE lattice=2921310 maskedLand=230595 noStrip=655802 noP1=0 step=25
- STRIPCAL naive n=2265508 p50=3.77 p90=72.18 p99=173.09 max=222.21 -> threshold=173.09
- STRIP surface=naive n=2265508 p50=3.77 p90=72.18 p99=173.09 max=222.21 overThreshold=22655
- RUNGSIT sits=54255 stripJustified=237 nearSounding=222 unexplained=53796
- SCLUSTERS n=3
- SCLUSTER rank=0 n=18537 worst=222.21 mean=195.30 bbox=32300,250..36200,5375 worstAt=34575,325 z=469.66 lin=247.45 truth=0.0 ring=0 snd=3004 neither=15533
- HOLDOUT truth=GR5V6K02.chart surface=naive n=294 inHull=294 meanAbs=2.90 p99=10.58 max=16.95 min=-17.27 over10=4 over20=0 under10=7
- XCLUSTERS n=2
- XCLUSTER rank=0 n=3 worst=16.95 mean=13.59 bbox=3998,11656..4151,11774 worstAt=4008,11656 z=41.95 lin=42.02 truth=25.0 ring=0 snd=3 neither=0
- HOLDOUT truth=GR5V6K03.chart surface=naive n=1794 inHull=1794 meanAbs=5.57 p99=16.59 max=38.14 min=-45.71 over10=55 over20=8 under10=256
- XCLUSTERS n=30
- XCLUSTER rank=0 n=2 worst=38.14 mean=24.65 bbox=19013,21664..19322,21712 worstAt=19322,21712 z=89.14 lin=89.74 truth=51.0 ring=0 snd=2 neither=0

## GR4APP12 / tension

## JP34NC8G / canonical
- BUILD surface=canonical detail=inserted 4096: coarse-topo 4043, hormann-topo 52, pocket-topo 1, tension-heights nonP1 4079/4096, coplanar-p1 17, closedct 1/1, clamps 140/0, wall-nodes 26986, height-src dean 4043/coarse-p1 0/hormann 52/closed-pocket 1
- MINIMA surface=canonical inserted=4096 unmatched=0 minima=6 ring=0 snd=6 neither=0 sndRangeM=1652.0 ringsClosed=118
- MINEVID bits=33 n=1
- MINEVID bits=65 n=5
- STRIPLATTICE lattice=2438966 maskedLand=7737488 noStrip=785551 noP1=0 step=25
- STRIPCAL naive n=1653415 p50=0.96 p90=5.45 p99=7.90 max=9.89 -> threshold=7.90
- STRIP surface=canonical n=1653415 p50=1.05 p90=5.65 p99=8.18 max=29.74 overThreshold=23445
- RUNGSIT sits=140601 stripJustified=65763 nearSounding=917 unexplained=73921
- SCLUSTERS n=987
- SCLUSTER rank=0 n=371 worst=29.74 mean=15.63 bbox=68975,22275..69625,23275 worstAt=69325,22525 z=36.36 lin=6.62 truth=0.0 ring=0 snd=371 neither=0
- HOLDOUT truth=JP54NC8H.chart surface=canonical n=3862 inHull=3862 meanAbs=6.48 p99=13.99 max=18.27 min=-42.26 over10=70 over20=0 under10=882
- XCLUSTERS n=6
- XCLUSTER rank=0 n=57 worst=18.27 mean=14.97 bbox=22937,15629..23508,18947 worstAt=22989,18573 z=18.37 lin=18.75 truth=0.1 ring=0 snd=46 neither=11
- HOLDOUT truth=JP54NC8J.chart surface=canonical n=3617 inHull=3617 meanAbs=8.07 p99=5.99 max=18.30 min=-104.91 over10=14 over20=0 under10=946
- XCLUSTERS n=7
- XCLUSTER rank=0 n=7 worst=18.30 mean=16.07 bbox=91300,8903..91521,9253 worstAt=91423,9020 z=18.80 lin=18.04 truth=0.5 ring=0 snd=0 neither=7

## JP34NC8G / naive
- BUILD surface=naive detail=
- MINIMA surface=naive inserted=0 unmatched=0 minima=0 ring=0 snd=0 neither=0 sndRangeM=1652.0 ringsClosed=118
- STRIPLATTICE lattice=2440127 maskedLand=7736327 noStrip=785551 noP1=0 step=25
- STRIPCAL naive n=1654576 p50=0.96 p90=5.45 p99=7.90 max=9.89 -> threshold=7.90
- STRIP surface=naive n=1654576 p50=0.96 p90=5.45 p99=7.90 max=9.89 overThreshold=16545
- RUNGSIT sits=163695 stripJustified=73490 nearSounding=986 unexplained=89219
- SCLUSTERS n=973
- SCLUSTER rank=0 n=3052 worst=9.89 mean=8.39 bbox=25250,11425..28450,15200 worstAt=26800,14275 z=29.98 lin=20.09 truth=0.0 ring=0 snd=1920 neither=1132
- HOLDOUT truth=JP54NC8H.chart surface=naive n=3862 inHull=3862 meanAbs=6.46 p99=13.33 max=18.27 min=-42.26 over10=65 over20=0 under10=878
- XCLUSTERS n=6
- XCLUSTER rank=0 n=57 worst=18.27 mean=14.97 bbox=22937,15629..23508,18947 worstAt=22989,18573 z=18.37 lin=18.75 truth=0.1 ring=0 snd=46 neither=11
- HOLDOUT truth=JP54NC8J.chart surface=naive n=3617 inHull=3617 meanAbs=8.07 p99=5.91 max=18.30 min=-104.91 over10=14 over20=0 under10=944
- XCLUSTERS n=7
- XCLUSTER rank=0 n=7 worst=18.30 mean=16.07 bbox=91300,8903..91521,9253 worstAt=91423,9020 z=18.80 lin=18.04 truth=0.5 ring=0 snd=0 neither=7

## JP34NC8G / tension
- BUILD surface=tension detail=free 34326, pcg 250, evidence nonP1 32720/34326, coplanar-p1 1606, closedct 0/0, clamps 4675/1035, wall-nodes 26986
- MINIMA surface=tension inserted=34326 unmatched=0 minima=20 ring=0 snd=20 neither=0 sndRangeM=1652.0 ringsClosed=118
- MINEVID bits=1 n=18
- MINEVID bits=9 n=2
- STRIPLATTICE lattice=2537271 maskedLand=7636637 noStrip=792892 noP1=0 step=25
- STRIPCAL naive n=1744379 p50=0.87 p90=5.38 p99=7.86 max=9.89 -> threshold=7.86
- STRIP surface=tension n=1744379 p50=1.49 p90=6.70 p99=13.15 max=59.51 overThreshold=96746
- RUNGSIT sits=198885 stripJustified=57032 nearSounding=1006 unexplained=140847
- SCLUSTERS n=728
- SCLUSTER rank=0 n=431 worst=59.51 mean=32.14 bbox=60875,23275..61600,23850 worstAt=61375,23675 z=60.25 lin=0.74 truth=0.0 ring=0 snd=431 neither=0
- HOLDOUT truth=JP54NC8H.chart surface=tension n=3862 inHull=3862 meanAbs=6.10 p99=13.69 max=18.83 min=-41.33 over10=69 over20=0 under10=791
- XCLUSTERS n=6
- XCLUSTER rank=0 n=61 worst=18.83 mean=15.07 bbox=22937,15629..23508,18984 worstAt=23291,18368 z=18.93 lin=19.01 truth=0.1 ring=0 snd=50 neither=11
- HOLDOUT truth=JP54NC8J.chart surface=tension n=3617 inHull=3617 meanAbs=7.95 p99=4.58 max=18.30 min=-102.00 over10=9 over20=0 under10=939
- XCLUSTERS n=3
- XCLUSTER rank=0 n=7 worst=18.30 mean=16.07 bbox=91300,8903..91521,9253 worstAt=91423,9020 z=18.80 lin=18.04 truth=0.5 ring=0 snd=0 neither=7

## trench_80 / canonical
- BUILD surface=canonical detail=inserted 389: coarse-topo 389, hormann-topo 0, pocket-topo 0, tension-heights nonP1 386/389, coplanar-p1 3, closedct 0/0, clamps 0/0, wall-nodes 0, height-src dean 377/coarse-p1 12/hormann 0/closed-pocket 0
- MINIMA surface=canonical inserted=389 unmatched=0 minima=0 ring=0 snd=0 neither=0 sndRangeM=2348.1 ringsClosed=0
- STRIPLATTICE lattice=70638 maskedLand=0 noStrip=1785 noP1=0 step=25
- STRIPCAL naive n=68853 p50=0.04 p90=1.10 p99=2.66 max=4.42 -> threshold=2.66
- STRIP surface=canonical n=68853 p50=0.14 p90=1.45 p99=3.48 max=4.86 overThreshold=2111
- RUNGSIT sits=145 stripJustified=137 nearSounding=0 unexplained=8
- SCLUSTERS n=20
- SCLUSTER rank=0 n=220 worst=4.86 mean=3.44 bbox=100,1225..400,1700 worstAt=225,1500 z=176.18 lin=171.32 truth=0.0 ring=0 snd=220 neither=0

## trench_80 / naive
- BUILD surface=naive detail=
- MINIMA surface=naive inserted=0 unmatched=0 minima=0 ring=0 snd=0 neither=0 sndRangeM=2348.1 ringsClosed=0
- STRIPLATTICE lattice=70638 maskedLand=0 noStrip=1785 noP1=0 step=25
- STRIPCAL naive n=68853 p50=0.04 p90=1.10 p99=2.66 max=4.42 -> threshold=2.66
- STRIP surface=naive n=68853 p50=0.04 p90=1.10 p99=2.66 max=4.42 overThreshold=688
- RUNGSIT sits=2352 stripJustified=1114 nearSounding=0 unexplained=1238
- SCLUSTERS n=2
- SCLUSTER rank=0 n=687 worst=4.42 mean=3.30 bbox=1525,8775..3350,9150 worstAt=2925,9150 z=277.63 lin=273.20 truth=0.0 ring=0 snd=687 neither=0

## trench_80 / tension
- BUILD surface=tension detail=free 1520, pcg 250, evidence nonP1 1506/1520, coplanar-p1 14, closedct 0/0, clamps 15/0, wall-nodes 0
- MINIMA surface=tension inserted=1520 unmatched=0 minima=3 ring=0 snd=3 neither=0 sndRangeM=2348.1 ringsClosed=0
- MINEVID bits=1 n=3
- STRIPLATTICE lattice=70638 maskedLand=0 noStrip=1785 noP1=0 step=25
- STRIPCAL naive n=68853 p50=0.04 p90=1.10 p99=2.66 max=4.42 -> threshold=2.66
- STRIP surface=tension n=68853 p50=0.11 p90=1.53 p99=3.99 max=7.74 overThreshold=2467
- RUNGSIT sits=210 stripJustified=39 nearSounding=0 unexplained=171
- SCLUSTERS n=8
- SCLUSTER rank=0 n=476 worst=7.74 mean=4.66 bbox=50,1150..575,1775 worstAt=250,1525 z=179.73 lin=171.99 truth=0.0 ring=0 snd=476 neither=0

## US5BALAD / canonical
- BUILD surface=canonical detail=inserted 4096: coarse-topo 4016, hormann-topo 73, pocket-topo 7, tension-heights nonP1 3505/4096, coplanar-p1 591, closedct 1/7, clamps 578/12, wall-nodes 97, height-src dean 957/coarse-p1 3059/hormann 73/closed-pocket 7
- MINIMA surface=canonical inserted=4096 unmatched=0 minima=13 ring=0 snd=10 neither=3 sndRangeM=522.7 ringsClosed=65
- MINEVID bits=25 n=13
- STRIPLATTICE lattice=84588 maskedLand=551 noStrip=500 noP1=0 step=25
- STRIPCAL naive n=84088 p50=-0.01 p90=0.41 p99=0.88 max=1.72 -> threshold=0.88
- STRIP surface=canonical n=84088 p50=-0.01 p90=0.42 p99=0.88 max=2.41 overThreshold=873
- RUNGSIT sits=13004 stripJustified=12606 nearSounding=28 unexplained=370
- SCLUSTERS n=33
- SCLUSTER rank=0 n=112 worst=2.41 mean=1.73 bbox=950,7975..1325,8325 worstAt=1250,8050 z=9.87 lin=7.46 truth=0.0 ring=0 snd=0 neither=112

## US5BALAD / naive
- BUILD surface=naive detail=
- MINIMA surface=naive inserted=0 unmatched=0 minima=0 ring=0 snd=0 neither=0 sndRangeM=522.7 ringsClosed=65
- STRIPLATTICE lattice=84448 maskedLand=691 noStrip=500 noP1=0 step=25
- STRIPCAL naive n=83948 p50=-0.01 p90=0.41 p99=0.88 max=1.72 -> threshold=0.88
- STRIP surface=naive n=83948 p50=-0.01 p90=0.41 p99=0.88 max=1.72 overThreshold=839
- RUNGSIT sits=13701 stripJustified=13404 nearSounding=30 unexplained=267
- SCLUSTERS n=24
- SCLUSTER rank=0 n=110 worst=1.72 mean=1.49 bbox=950,7975..1300,8325 worstAt=1225,8075 z=9.10 lin=7.38 truth=0.0 ring=0 snd=0 neither=110

## US5BALAD / tension
- BUILD surface=tension detail=free 20272, pcg 250, evidence nonP1 17647/20272, coplanar-p1 2625, closedct 0/0, clamps 242/22, wall-nodes 97
- MINIMA surface=tension inserted=20272 unmatched=0 minima=62 ring=0 snd=61 neither=1 sndRangeM=522.7 ringsClosed=65
- MINEVID bits=1 n=58
- MINEVID bits=9 n=4
- STRIPLATTICE lattice=84577 maskedLand=556 noStrip=500 noP1=0 step=25
- STRIPCAL naive n=84077 p50=-0.01 p90=0.41 p99=0.88 max=1.72 -> threshold=0.88
- STRIP surface=tension n=84077 p50=-0.01 p90=0.44 p99=0.96 max=2.41 overThreshold=1363
- RUNGSIT sits=9719 stripJustified=9170 nearSounding=103 unexplained=446
- SCLUSTERS n=39
- SCLUSTER rank=0 n=111 worst=2.41 mean=1.67 bbox=950,7975..1325,8325 worstAt=1250,8050 z=9.87 lin=7.46 truth=0.0 ring=0 snd=0 neither=111

## US5BALAE / canonical
- BUILD surface=canonical detail=inserted 1603: coarse-topo 1597, hormann-topo 6, pocket-topo 0, tension-heights nonP1 1466/1603, coplanar-p1 137, closedct 0/0, clamps 8/0, wall-nodes 11, height-src dean 419/coarse-p1 1178/hormann 6/closed-pocket 0
- MINIMA surface=canonical inserted=1603 unmatched=0 minima=1 ring=0 snd=1 neither=0 sndRangeM=829.8 ringsClosed=8
- MINEVID bits=25 n=1
- STRIPLATTICE lattice=82942 maskedLand=855 noStrip=4400 noP1=0 step=25
- STRIPCAL naive n=78542 p50=-0.02 p90=0.58 p99=1.63 max=2.34 -> threshold=1.63
- STRIP surface=canonical n=78542 p50=-0.02 p90=0.60 p99=1.67 max=2.62 overThreshold=922
- RUNGSIT sits=4945 stripJustified=4297 nearSounding=40 unexplained=608
- SCLUSTERS n=57
- SCLUSTER rank=0 n=550 worst=2.62 mean=2.05 bbox=2400,7650..3075,8300 worstAt=2925,8050 z=8.85 lin=6.24 truth=0.0 ring=0 snd=498 neither=52

## US5BALAE / naive
- BUILD surface=naive detail=
- MINIMA surface=naive inserted=0 unmatched=0 minima=0 ring=0 snd=0 neither=0 sndRangeM=829.8 ringsClosed=8
- STRIPLATTICE lattice=82942 maskedLand=855 noStrip=4400 noP1=0 step=25
- STRIPCAL naive n=78542 p50=-0.02 p90=0.58 p99=1.63 max=2.34 -> threshold=1.63
- STRIP surface=naive n=78542 p50=-0.02 p90=0.58 p99=1.63 max=2.34 overThreshold=785
- RUNGSIT sits=4944 stripJustified=4607 nearSounding=31 unexplained=306
- SCLUSTERS n=57
- SCLUSTER rank=0 n=413 worst=2.34 mean=1.89 bbox=2400,7625..3075,8300 worstAt=2975,7925 z=8.50 lin=6.16 truth=0.0 ring=0 snd=413 neither=0

## US5BALAE / tension
- BUILD surface=tension detail=free 8836, pcg 250, evidence nonP1 7717/8836, coplanar-p1 1119, closedct 0/0, clamps 289/0, wall-nodes 11
- MINIMA surface=tension inserted=8836 unmatched=0 minima=18 ring=0 snd=18 neither=0 sndRangeM=829.8 ringsClosed=8
- MINEVID bits=1 n=18
- STRIPLATTICE lattice=83119 maskedLand=440 noStrip=4588 noP1=0 step=25
- STRIPCAL naive n=78531 p50=-0.02 p90=0.58 p99=1.63 max=2.34 -> threshold=1.63
- STRIP surface=tension n=78531 p50=-0.02 p90=0.66 p99=2.05 max=3.15 overThreshold=1932
- RUNGSIT sits=5398 stripJustified=3938 nearSounding=124 unexplained=1336
- SCLUSTERS n=13
- SCLUSTER rank=0 n=537 worst=3.15 mean=2.28 bbox=5875,625..6350,1625 worstAt=6175,1325 z=9.10 lin=5.95 truth=0.0 ring=0 snd=97 neither=440

## US5BALAF / canonical
- BUILD surface=canonical detail=inserted 2171: coarse-topo 2145, hormann-topo 5, pocket-topo 21, tension-heights nonP1 2004/2171, coplanar-p1 167, closedct 3/21, clamps 28/0, wall-nodes 1109, height-src dean 479/coarse-p1 1666/hormann 5/closed-pocket 21
- MINIMA surface=canonical inserted=2171 unmatched=0 minima=7 ring=0 snd=7 neither=0 sndRangeM=215.3 ringsClosed=4
- MINEVID bits=11 n=5
- MINEVID bits=25 n=2
- STRIPLATTICE lattice=37159 maskedLand=36163 noStrip=5132 noP1=0 step=25
- STRIPCAL naive n=32027 p50=0.01 p90=0.56 p99=1.26 max=1.69 -> threshold=1.26
- STRIP surface=canonical n=32027 p50=0.02 p90=0.58 p99=1.27 max=1.69 overThreshold=332
- RUNGSIT sits=2593 stripJustified=2364 nearSounding=97 unexplained=132
- SCLUSTERS n=10
- SCLUSTER rank=0 n=64 worst=1.69 mean=1.42 bbox=1650,2875..2000,3300 worstAt=1925,3250 z=5.38 lin=3.69 truth=0.0 ring=0 snd=45 neither=19

## US5BALAF / naive
- BUILD surface=naive detail=
- MINIMA surface=naive inserted=0 unmatched=0 minima=0 ring=0 snd=0 neither=0 sndRangeM=215.3 ringsClosed=4
- STRIPLATTICE lattice=35886 maskedLand=37436 noStrip=5132 noP1=0 step=25
- STRIPCAL naive n=30754 p50=0.02 p90=0.58 p99=1.27 max=1.69 -> threshold=1.27
- STRIP surface=naive n=30754 p50=0.02 p90=0.58 p99=1.27 max=1.69 overThreshold=307
- RUNGSIT sits=2524 stripJustified=2303 nearSounding=94 unexplained=127
- SCLUSTERS n=12
- SCLUSTER rank=0 n=60 worst=1.69 mean=1.43 bbox=1675,2925..2000,3300 worstAt=1925,3250 z=5.38 lin=3.69 truth=0.0 ring=0 snd=42 neither=18

## US5BALAF / tension
- BUILD surface=tension detail=free 6319, pcg 250, evidence nonP1 5643/6319, coplanar-p1 676, closedct 0/0, clamps 44/0, wall-nodes 1109
- MINIMA surface=tension inserted=6319 unmatched=0 minima=12 ring=0 snd=12 neither=0 sndRangeM=215.3 ringsClosed=4
- MINEVID bits=1 n=12
- STRIPLATTICE lattice=37294 maskedLand=35964 noStrip=5132 noP1=0 step=25
- STRIPCAL naive n=32162 p50=0.01 p90=0.56 p99=1.26 max=1.69 -> threshold=1.26
- STRIP surface=tension n=32162 p50=0.02 p90=0.65 p99=1.42 max=1.92 overThreshold=794
- RUNGSIT sits=2289 stripJustified=1781 nearSounding=137 unexplained=371
- SCLUSTERS n=9
- SCLUSTER rank=0 n=706 worst=1.92 mean=1.41 bbox=1225,2675..2025,4800 worstAt=1875,3100 z=5.78 lin=3.86 truth=0.0 ring=0 snd=274 neither=432

## GR4 / canonical
- BUILD surface=canonical detail=inserted 4096: coarse-topo 4065, hormann-topo 31, pocket-topo 0, tension-heights nonP1 4085/4096, coplanar-p1 11, closedct 0/0, clamps 7/0, wall-nodes 14711, height-src dean 4065/coarse-p1 0/hormann 31/closed-pocket 0
- MINIMA surface=canonical inserted=4096 unmatched=0 minima=3 ring=0 snd=0 neither=3 sndRangeM=300.0 ringsClosed=68
- MINEVID bits=33 n=1
- MINEVID bits=65 n=2
- STRIPLATTICE lattice=2921068 maskedLand=230837 noStrip=655803 noP1=0 step=25
- STRIPCAL naive n=2265265 p50=3.78 p90=72.18 p99=173.09 max=222.21 -> threshold=173.09
- STRIP surface=canonical n=2265265 p50=5.43 p90=71.98 p99=173.09 max=222.21 overThreshold=22652
- RUNGSIT sits=38990 stripJustified=232 nearSounding=194 unexplained=38564
- SCLUSTERS n=3
- SCLUSTER rank=0 n=18535 worst=222.21 mean=195.30 bbox=32300,250..36200,5375 worstAt=34575,325 z=469.66 lin=247.45 truth=0.0 ring=0 snd=544 neither=17991
- HOLDOUT truth=GR5V6K03.chart surface=canonical n=1794 inHull=1794 meanAbs=5.43 p99=17.46 max=38.14 min=-45.71 over10=61 over20=8 under10=240
- XCLUSTERS n=28
- XCLUSTER rank=0 n=4 worst=38.14 mean=18.24 bbox=19013,21664..19322,22208 worstAt=19322,21712 z=89.14 lin=89.74 truth=51.0 ring=0 snd=0 neither=4

## enc_us5ny1cm_sub / canonical (channel, no truth pair)
- MINIMA surface=canonical inserted=102 unmatched=0 minima=1 ring=0 snd=0 neither=1 sndRangeM=596.1 ringsClosed=3
- STRIPCAL naive n=39835 p50=-0.50 p90=4.46 p99=7.59 max=8.48 -> threshold=7.59
- STRIP surface=canonical n=39835 p50=-2.49 p90=7.94 p99=10.16 max=11.23 overThreshold=4452
- RUNGSIT sits=13898 stripJustified=101 nearSounding=6 unexplained=13791
- SCLUSTER rank=0 n=2250 worst=11.23 mean=9.13 bbox=3332,5800..5132,7350 worstAt=4932,6450 z=18.20 lin=6.97 truth=0.0 ring=0 snd=0 neither=2250

## enc_us5ny1cm_sub / naive (channel, no truth pair)
- MINIMA surface=naive inserted=0 unmatched=0 minima=0 ring=0 snd=0 neither=0 sndRangeM=596.1 ringsClosed=3
- STRIPCAL naive n=39857 p50=-0.50 p90=4.46 p99=7.59 max=8.48 -> threshold=7.59
- STRIP surface=naive n=39857 p50=-0.50 p90=4.46 p99=7.59 max=8.48 overThreshold=398
- RUNGSIT sits=136 stripJustified=29 nearSounding=8 unexplained=99
- SCLUSTER rank=0 n=373 worst=8.48 mean=7.99 bbox=2732,2425..3482,3575 worstAt=3282,2950 z=18.19 lin=9.72 truth=0.0 ring=0 snd=47 neither=326

## enc_us5ny1cm_sub / tension (channel, no truth pair)
- MINIMA surface=tension inserted=519 unmatched=0 minima=1 ring=0 snd=1 neither=0 sndRangeM=596.1 ringsClosed=3
- STRIPCAL naive n=38441 p50=-0.41 p90=4.52 p99=7.62 max=8.48 -> threshold=7.62
- STRIP surface=tension n=38441 p50=-0.37 p90=4.11 p99=5.98 max=8.67 overThreshold=30
- RUNGSIT sits=3045 stripJustified=91 nearSounding=4 unexplained=2950
- SCLUSTER rank=0 n=7 worst=8.67 mean=8.12 bbox=3007,2025..3057,2150 worstAt=3007,2050 z=18.55 lin=9.88 truth=0.0 ring=0 snd=7 neither=0

## trench_80 / canonical (channel, no truth pair)
- MINIMA surface=canonical inserted=389 unmatched=0 minima=0 ring=0 snd=0 neither=0 sndRangeM=2348.1 ringsClosed=0
- STRIPCAL naive n=68853 p50=0.04 p90=1.10 p99=2.66 max=4.42 -> threshold=2.66
- STRIP surface=canonical n=68853 p50=0.14 p90=1.45 p99=3.48 max=4.86 overThreshold=2111
- RUNGSIT sits=145 stripJustified=137 nearSounding=0 unexplained=8
- SCLUSTER rank=0 n=220 worst=4.86 mean=3.44 bbox=100,1225..400,1700 worstAt=225,1500 z=176.18 lin=171.32 truth=0.0 ring=0 snd=220 neither=0

## trench_80 / naive (channel, no truth pair)
- MINIMA surface=naive inserted=0 unmatched=0 minima=0 ring=0 snd=0 neither=0 sndRangeM=2348.1 ringsClosed=0
- STRIPCAL naive n=68853 p50=0.04 p90=1.10 p99=2.66 max=4.42 -> threshold=2.66
- STRIP surface=naive n=68853 p50=0.04 p90=1.10 p99=2.66 max=4.42 overThreshold=688
- RUNGSIT sits=2352 stripJustified=1114 nearSounding=0 unexplained=1238
- SCLUSTER rank=0 n=687 worst=4.42 mean=3.30 bbox=1525,8775..3350,9150 worstAt=2925,9150 z=277.63 lin=273.20 truth=0.0 ring=0 snd=687 neither=0

## trench_80 / tension (channel, no truth pair)
- MINIMA surface=tension inserted=1520 unmatched=0 minima=3 ring=0 snd=3 neither=0 sndRangeM=2348.1 ringsClosed=0
- STRIPCAL naive n=68853 p50=0.04 p90=1.10 p99=2.66 max=4.42 -> threshold=2.66
- STRIP surface=tension n=68853 p50=0.11 p90=1.53 p99=3.99 max=7.74 overThreshold=2467
- RUNGSIT sits=210 stripJustified=39 nearSounding=0 unexplained=171
- SCLUSTER rank=0 n=476 worst=7.74 mean=4.66 bbox=50,1150..575,1775 worstAt=250,1525 z=179.73 lin=171.99 truth=0.0 ring=0 snd=476 neither=0

## US5BALAD / canonical (channel, no truth pair)
- MINIMA surface=canonical inserted=4096 unmatched=0 minima=13 ring=0 snd=10 neither=3 sndRangeM=522.7 ringsClosed=65
- STRIPCAL naive n=84088 p50=-0.01 p90=0.41 p99=0.88 max=1.72 -> threshold=0.88
- STRIP surface=canonical n=84088 p50=-0.01 p90=0.42 p99=0.88 max=2.41 overThreshold=873
- RUNGSIT sits=13004 stripJustified=12606 nearSounding=28 unexplained=370
- SCLUSTER rank=0 n=112 worst=2.41 mean=1.73 bbox=950,7975..1325,8325 worstAt=1250,8050 z=9.87 lin=7.46 truth=0.0 ring=0 snd=0 neither=112

## US5BALAD / naive (channel, no truth pair)
- MINIMA surface=naive inserted=0 unmatched=0 minima=0 ring=0 snd=0 neither=0 sndRangeM=522.7 ringsClosed=65
- STRIPCAL naive n=83948 p50=-0.01 p90=0.41 p99=0.88 max=1.72 -> threshold=0.88
- STRIP surface=naive n=83948 p50=-0.01 p90=0.41 p99=0.88 max=1.72 overThreshold=839
- RUNGSIT sits=13701 stripJustified=13404 nearSounding=30 unexplained=267
- SCLUSTER rank=0 n=110 worst=1.72 mean=1.49 bbox=950,7975..1300,8325 worstAt=1225,8075 z=9.10 lin=7.38 truth=0.0 ring=0 snd=0 neither=110

## US5BALAD / tension (channel, no truth pair)
- MINIMA surface=tension inserted=20272 unmatched=0 minima=62 ring=0 snd=61 neither=1 sndRangeM=522.7 ringsClosed=65
- STRIPCAL naive n=84077 p50=-0.01 p90=0.41 p99=0.88 max=1.72 -> threshold=0.88
- STRIP surface=tension n=84077 p50=-0.01 p90=0.44 p99=0.96 max=2.41 overThreshold=1363
- RUNGSIT sits=9719 stripJustified=9170 nearSounding=103 unexplained=446
- SCLUSTER rank=0 n=111 worst=2.41 mean=1.67 bbox=950,7975..1325,8325 worstAt=1250,8050 z=9.87 lin=7.46 truth=0.0 ring=0 snd=0 neither=111

## US5BALAE / canonical (channel, no truth pair)
- MINIMA surface=canonical inserted=1603 unmatched=0 minima=1 ring=0 snd=1 neither=0 sndRangeM=829.8 ringsClosed=8
- STRIPCAL naive n=78542 p50=-0.02 p90=0.58 p99=1.63 max=2.34 -> threshold=1.63
- STRIP surface=canonical n=78542 p50=-0.02 p90=0.60 p99=1.67 max=2.62 overThreshold=922
- RUNGSIT sits=4945 stripJustified=4297 nearSounding=40 unexplained=608
- SCLUSTER rank=0 n=550 worst=2.62 mean=2.05 bbox=2400,7650..3075,8300 worstAt=2925,8050 z=8.85 lin=6.24 truth=0.0 ring=0 snd=498 neither=52

## US5BALAE / naive (channel, no truth pair)
- MINIMA surface=naive inserted=0 unmatched=0 minima=0 ring=0 snd=0 neither=0 sndRangeM=829.8 ringsClosed=8
- STRIPCAL naive n=78542 p50=-0.02 p90=0.58 p99=1.63 max=2.34 -> threshold=1.63
- STRIP surface=naive n=78542 p50=-0.02 p90=0.58 p99=1.63 max=2.34 overThreshold=785
- RUNGSIT sits=4944 stripJustified=4607 nearSounding=31 unexplained=306
- SCLUSTER rank=0 n=413 worst=2.34 mean=1.89 bbox=2400,7625..3075,8300 worstAt=2975,7925 z=8.50 lin=6.16 truth=0.0 ring=0 snd=413 neither=0

## US5BALAE / tension (channel, no truth pair)
- MINIMA surface=tension inserted=8836 unmatched=0 minima=18 ring=0 snd=18 neither=0 sndRangeM=829.8 ringsClosed=8
- STRIPCAL naive n=78531 p50=-0.02 p90=0.58 p99=1.63 max=2.34 -> threshold=1.63
- STRIP surface=tension n=78531 p50=-0.02 p90=0.66 p99=2.05 max=3.15 overThreshold=1932
- RUNGSIT sits=5398 stripJustified=3938 nearSounding=124 unexplained=1336
- SCLUSTER rank=0 n=537 worst=3.15 mean=2.28 bbox=5875,625..6350,1625 worstAt=6175,1325 z=9.10 lin=5.95 truth=0.0 ring=0 snd=97 neither=440

## US5BALAF / canonical (channel, no truth pair)
- MINIMA surface=canonical inserted=2171 unmatched=0 minima=7 ring=0 snd=7 neither=0 sndRangeM=215.3 ringsClosed=4
- STRIPCAL naive n=32027 p50=0.01 p90=0.56 p99=1.26 max=1.69 -> threshold=1.26
- STRIP surface=canonical n=32027 p50=0.02 p90=0.58 p99=1.27 max=1.69 overThreshold=332
- RUNGSIT sits=2593 stripJustified=2364 nearSounding=97 unexplained=132
- SCLUSTER rank=0 n=64 worst=1.69 mean=1.42 bbox=1650,2875..2000,3300 worstAt=1925,3250 z=5.38 lin=3.69 truth=0.0 ring=0 snd=45 neither=19

## US5BALAF / naive (channel, no truth pair)
- MINIMA surface=naive inserted=0 unmatched=0 minima=0 ring=0 snd=0 neither=0 sndRangeM=215.3 ringsClosed=4
- STRIPCAL naive n=30754 p50=0.02 p90=0.58 p99=1.27 max=1.69 -> threshold=1.27
- STRIP surface=naive n=30754 p50=0.02 p90=0.58 p99=1.27 max=1.69 overThreshold=307
- RUNGSIT sits=2524 stripJustified=2303 nearSounding=94 unexplained=127
- SCLUSTER rank=0 n=60 worst=1.69 mean=1.43 bbox=1675,2925..2000,3300 worstAt=1925,3250 z=5.38 lin=3.69 truth=0.0 ring=0 snd=42 neither=18

## US5BALAF / tension (channel, no truth pair)
- MINIMA surface=tension inserted=6319 unmatched=0 minima=12 ring=0 snd=12 neither=0 sndRangeM=215.3 ringsClosed=4
- STRIPCAL naive n=32162 p50=0.01 p90=0.56 p99=1.26 max=1.69 -> threshold=1.26
- STRIP surface=tension n=32162 p50=0.02 p90=0.65 p99=1.42 max=1.92 overThreshold=794
- RUNGSIT sits=2289 stripJustified=1781 nearSounding=137 unexplained=371
- SCLUSTER rank=0 n=706 worst=1.92 mean=1.41 bbox=1225,2675..2025,4800 worstAt=1875,3100 z=5.78 lin=3.86 truth=0.0 ring=0 snd=274 neither=432

