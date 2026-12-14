"""Only draw the measured positions, turns and offsets from the frozen 10 m case."""
from preview import plot,plt,Line2D
import csv
with open('backlog/glm/inverse_study/trace.txt') as f:
    rows=list(csv.DictReader(f,delimiter=' '))
def col(name):
    return [float(r[name]) for r in rows]
ink,red,green='#102f48','#d94319','#007f78'
fig=plt.figure(figsize=(11,4.85))
gs=fig.add_gridspec(2,2,width_ratios=[1,1.65],height_ratios=[1,1.5],wspace=.24,hspace=.32)
ax=fig.add_subplot(gs[:,0])
for name,tag,c in [('REF','base',ink),('RECON','tipnarrow',red)]:
    plot(ax,tag,name,c,2.4)
    ax.collections[-1].set_capstyle('round')
ax.set(xlim=(32.86,33.12),ylim=(36.12,36.42),aspect='equal',xlabel='East (km)',ylabel='North (km)')
ax.plot([32.9522],[36.2023],marker='o',markersize=12,mfc='none',mec=green,mew=2)
ax.set_title('GR4APP12    /    308 m match',loc='left',color=ink,weight='bold',fontsize=12)
a,b=fig.add_subplot(gs[0,1]),fig.add_subplot(gs[1,1])
a.plot(col('s'),col('distance'),color=green,lw=2)
a.axhline(10,color='#89999e',ls='--')
a.set(ylim=(-.3,11),ylabel='Offset (m)',yticks=[0,5,10])
a.set_title('Position and turn along the same arc',loc='left',color=ink,weight='bold',fontsize=12)
b.plot(col('s'),col('ref'),color=ink,lw=1.8)
b.plot(col('s'),col('rec'),color=red,lw=1.8)
b.set(ylabel='Signed turn (°)',xlabel='Distance along the hidden contour (m)',ylim=(-30,35))
for axis in (a,b):
    axis.set_xlim(0,312)
    axis.axvline(76.7839,ls=':',color=green)
for axis in (a,b,ax):
    axis.grid(color='#e1ebef')
    axis.set_facecolor('#f6f9fa')
    axis.set_axisbelow(True)
    axis.tick_params(labelsize=8)
    for s in axis.spines.values(): s.set_visible(False)
b.annotate('25.2° turn, 1.0 m offset',xy=(76.7839,25.1613),xytext=(126,25),arrowprops={'arrowstyle':'->','color':green},color=green,fontsize=10)
fig.legend([Line2D([],[],color=c,lw=2.5) for c in [ink,red]],['Hidden 100 m','Reconstructed 100 m'],loc='upper center',bbox_to_anchor=(.5,1),ncol=2,frameon=False)
fig.subplots_adjust(left=.075,right=.98,top=.84,bottom=.14)
fig.savefig('gates/195_inverse_trace.png',dpi=115)
