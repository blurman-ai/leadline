"""Render a named pair on the fixed bend from exported segments, without smoothing."""
from preview import plot, plt, Line2D
import sys
name, left, left_title, right, right_title = sys.argv[1:]
fig, axes = plt.subplots(1,2,figsize=(10,5.6),sharey=True)
for ax,tag,title in zip(axes,[left,right],[left_title,right_title]):
    ax.set_facecolor('#f6f9fa')
    for key,source,color,lw in [('L1','base','#869ca8',1.4),('REF','base','#142e4c',2.9),('RECON',tag,'#d94621',2.2)]:
        plot(ax,source,key,color,lw)
        for collection in ax.collections:
            collection.set_capstyle('round')
    ax.set(xlim=(29.97,30.55),ylim=(37.21,37.79),aspect='equal',xlabel='East (km)')
    ax.set_title(title,loc='left',weight='bold',color='#142e4c',fontsize=11)
    ax.grid(color='#e4ebf0')
    ax.set_axisbelow(True)
    for spine in ax.spines.values():
        spine.set_visible(False)
    ax.plot(30.0969372,37.6650997,'o',color='#596c80',ms=4)
    ax.text(30.11,37.66,'135 m',color='#596c80',fontsize=9)
axes[0].set_ylabel('North (km)')
fig.suptitle('GR4APP12   /   The same bend at 32,768 inserted nodes',weight='bold',fontsize=13,x=.085,ha='left',color='#142e4c')
fig.legend([Line2D([],[],color=c,lw=2.5) for c in ['#142e4c','#d94621','#869ca8']],['Hidden 100 m','Reconstructed 100 m','Charted 50 m'],loc='upper center',bbox_to_anchor=(.5,.94),ncol=3,frameon=False)
fig.subplots_adjust(top=.8,bottom=.11,left=.08,right=.99,wspace=.04)
fig.savefig('gates/195_inverse_'+name+'.png',dpi=120)
