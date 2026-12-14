"""Display the same two chart arcs across three complete solves."""
from preview import plot, plt, Line2D
import csv
from pathlib import Path
with Path("backlog/glm/inverse_study/fixed.txt").open() as f:
    data={(r["plot"],r["site"]):float(r["pairedMax"]) for r in csv.DictReader(f,delimiter=' ')}
fig,axes=plt.subplots(2,3,figsize=(10.8,7.1))
ink,red='#102f48','#d94319'
arcs=Path('backlog/glm/inverse_study/arcs.txt').read_text().splitlines()
for col,(tag,title) in enumerate([('base','Default'),('verify32','Previous trial'),('link4','Link factor 4')]):
    for i,(site,x,y,dx,dy) in enumerate([('bend',29.79,37.1,.77,.72),('tight',34.00,38.15,.36,.335)]):
        ax=axes[i,col]
        ax.set_facecolor('#f4f8fa')
        for line,source,color,lw in [('REF','base',ink,2.8),('RECON',tag,red,1.9)]:
            plot(ax,source,line,color,lw)
            ax.collections[-1].set_capstyle('round')
            ax.collections[-1].set_alpha(.18)
            points=[r.split()[3:] for r in arcs if r.startswith(f'{tag}.plot {site} {line} ')]
            ax.plot([float(x)/1000 for x,y in points],[float(y)/1000 for x,y in points],color=color,lw=lw,marker='o',ms=4,markevery=[0,-1])
        ax.set(xlim=(x,x+dx),ylim=(y,y+dy),aspect='equal')
        if i==0: ax.set_title(title,fontsize=12,color=ink,weight='bold',loc='left',pad=8)
        ax.grid(color='#dde5ec')
        ax.set_axisbelow(True)
        ax.tick_params(labelsize=8)
        for s in ax.spines.values(): s.set_visible(False)
        if col: ax.tick_params(labelleft=False)
        if not col: ax.set_ylabel(['Bend   /   532 m','Eastern arc   /   145 m'][i],color=ink,weight='bold')
        ax.text(.95,.06,f"{data[tag+'.plot',site]:.1f} m",weight='bold',ha='right',transform=ax.transAxes,color=ink,bbox=dict(fc='white',ec='#cfdee6',boxstyle='round,pad=.35'))
fig.suptitle('GR4APP12    /    Maximum separation along two fixed arcs',weight='bold',fontsize=14,x=.074,ha='left',color=ink)
fig.legend([Line2D([],[],color=c,lw=2.5) for c in [ink,red]],['Hidden 100 m','Reconstructed 100 m'],loc='upper center',bbox_to_anchor=(.5,.946),ncol=2,frameon=False)
fig.subplots_adjust(top=.84,bottom=.07,left=.07,right=.99,wspace=.03,hspace=.18)
fig.text(.5,.009,'Chart coordinates in km. Matched by equal fractions of arc length between projected endpoints.',ha='center',fontsize=9,color='#3f596c')
fig.savefig('gates/195_inverse_trade.png',dpi=115)
