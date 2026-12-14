"""Plot only the exported segments of a common holdout crop."""
from pathlib import Path
from matplotlib import pyplot as plt
from matplotlib.collections import LineCollection
from matplotlib.lines import Line2D
import sys
root = Path('data-local/inverse')
def plot(ax, tag, name, color, width, style='solid'):
    seg = []
    for line in (root / (tag+'.plot')).read_text().splitlines():
        r = line.split()
        if r[:2] == ['PLAN', name]:
            x,y,u,v = map(float,r[2:6])
            seg.append([(x/1000,y/1000),(u/1000,v/1000)])
    ax.add_collection(LineCollection(seg, colors=color, linewidths=width, linestyles=style))
def panel(ax, tag, scale, limits):
    ax.set_facecolor('#f6f9fa')
    for name in ('L1','L2'):
        plot(ax,'base',name,'#aab9c2',1)
    plot(ax,'base','REF','#142e4c',2.6)
    plot(ax,tag,'RECON','#da4a24',1.7)
    ax.set(xlim=limits[:2],ylim=limits[2:],aspect='equal',xlabel='East (km)')
    ax.set_title('Tension scale '+scale,loc='left',weight='bold',color='#142e4c',fontsize=11)
    ax.grid(color='#e4ebf0')
    ax.set_axisbelow(True)
    for s in ax.spines.values(): s.set_visible(False)
if __name__=='__main__':
    fig,axs=plt.subplots(1,2,figsize=(10,5.6),sharey=True)
    limits = [26.82,34.79,32.38,40.35] if len(sys.argv)==1 else list(map(float,sys.argv[1:5]))
    panel(axs[0],'base','2.5',limits)
    panel(axs[1],'ts10','10',limits)
    axs[0].set_ylabel('North (km)')
    fig.suptitle('GR4APP12   /   Reconstructing the hidden 100 m contour',weight='bold',fontsize=14,x=.075,ha='left',color='#142e4c')
    fig.legend([Line2D([],[],color=c,lw=2.5) for c in ['#142e4c','#da4a24','#aab9c2']],['Hidden 100 m','Reconstructed 100 m','Charted 50 / 200 m'],loc='upper center',bbox_to_anchor=(.5,.94),ncol=3,frameon=False)
    fig.subplots_adjust(top=.8,bottom=.11,left=.08,right=.99,wspace=.07)
    fig.savefig('gates/195_inverse_preview.png',dpi=125)
