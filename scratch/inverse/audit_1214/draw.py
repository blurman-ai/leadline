"""Plot saved bench exports only. No geometry or scoring."""
from pathlib import Path
import matplotlib.pyplot as plt
from matplotlib.collections import LineCollection
from matplotlib.lines import Line2D
from matplotlib.ticker import MultipleLocator

here = Path(__file__).resolve().parent
ink, teal, dark, red = '#122f44', '#008573', '#63768b', '#b6381f'
fig, axes = plt.subplots(1, 3, figsize=(14.4, 6.25), sharey=True)
fig.subplots_adjust(left=.06, right=.985, top=.77, bottom=.18, wspace=.085)
fig.text(.06,.922,'One inserted vertex changes which side of 10 m the surface reaches',
         fontsize=20, weight='bold', color=ink)
fig.text(.06,.865,'JP44MONC   /   Hidden 10 m contour   /   Identical chart coordinates in metres   /   Distance from the marked reference point to the nearest reconstructed segment', fontsize=11, color=dark)
for ax, (variant, title, delta) in zip(axes, [
        ('4093','4,093 insertions','1,181 m'),
        ('4094','4,094 insertions','143 m'),
        ('split','4,096 with kink splitting','1,181 m')]):
    layers = {'REF':[], 'RECON':[]}
    for row in (here/f'{variant}.plot').read_text().splitlines():
        tag, kind, *fields = row.split()
        if tag != 'PLAN':
            continue
        x,y,a,b = map(float, fields)
        if kind in layers:
            layers[kind].append(((x,y),(a,b)))
        if kind == 'SND' and 9600<x<12100 and 10600<y<13100:
            ax.plot(x,y,'o',ms=5,color=ink,zorder=6)
            ax.annotate(f'{a:.1f}',(x,y),xytext=(7,5) if a==10.2 else (-30,-12) if 11130<x<11140 else (-30,7),textcoords='offset points',color=ink,fontsize=9,zorder=7)
    ax.add_collection(LineCollection(layers['REF'],color=dark,lw=2,linestyle='--',zorder=3))
    ax.add_collection(LineCollection(layers['RECON'],color=teal,lw=3,zorder=4))
    ax.scatter([11239.92],[11741.07],s=70,marker='x',lw=2.5,color=red,zorder=7)
    if variant == '4094':
        ax.scatter([10824.8907],[12627.0053],marker='D',s=55,color=red,zorder=8)
        ax.annotate('9.853',(10824.8907,12627.0053),xytext=(-46,0),textcoords='offset points',weight='bold',color=red)
    ax.set(xlim=(9600,12100),ylim=(10600,13100),aspect='equal',facecolor='#f7fafb')
    ax.xaxis.set_major_locator(MultipleLocator(500))
    ax.tick_params(colors=dark,labelsize=8,length=0,pad=5)
    ax.grid(color='#dfe8eb',linewidth=.55)
    for edge in ax.spines.values(): edge.set_color('#e1e9ed')
    ax.set_title(title,loc='left',fontsize=12,weight='bold',color=ink,pad=10)
    ax.set_title(delta,loc='right',fontsize=12,weight='bold',color=red,pad=10)
handles=[Line2D([],[],color=c,ls=s,marker=m,lw=2.4,label=l) for c,s,m,l in
         [(dark,'--','','Hidden contour'),(teal,'-','','TIN reconstruction'),(ink,'','o','Chart sounding'),(red,'','x','Fixed reference point'),(red,'','D','Additional vertex')]]
fig.legend(handles=handles,loc='lower center',ncol=5,bbox_to_anchor=(.5,.068),frameon=False,labelcolor=ink)
fig.text(.5,.033,'Diagnostic comparison only. No independent seabed truth or confidence estimate. Advisory reconstruction, never for navigation.',ha='center',color=dark,fontsize=10)
fig.savefig(here.parents[2]/'gates/195_inverse_one_node.png',dpi=125)
