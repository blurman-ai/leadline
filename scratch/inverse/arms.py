"""Show the GR4 matched centres and the signed turns printed by bend --pairs."""
import csv
from preview import plot, plt, Line2D, root
navy, orange = '#142e4c','#d94621'
with (root/'link4.pairs').open() as f:
    rows={int(r['arm']):{k:float(v) for k,v in r.items()} for r in csv.DictReader(f,delimiter=' ') if r['s']=='4453'}
p=rows[10]
fig,axes=plt.subplots(1,3,figsize=(11.6,4.5))
ax=axes[0]
for series,tag,color in [('REF','base',navy),('RECON','link4',orange)]:
    plot(ax,tag,series,color,2)
    ax.collections[-1].set_capstyle('round')
ax.plot([p['x']/1000,p['qx']/1000],[p['y']/1000,p['qy']/1000],'o--',c='#007f78',lw=1.6,ms=5)
ax.set(xlim=(30.055,30.295),ylim=(37.28,37.52),xlabel='East (km)',ylabel='North (km)')
ax.set_title(f"Separation   {p['distance']:.1f} m",loc='left')
for a,h in zip(axes[1:],[10,100]):
    r=rows[h]
    for start,ctr,end,colour,angle in [('a','','b',navy,'refTurn'),('c','q','d',orange,'orientedTurn')]:
        for arm in (start,end):
            a.plot([0,r[arm+'x']-r[ctr+'x']],[0,r[arm+'y']-r[ctr+'y']],color=colour,lw=2.5,marker='o',ms=4)
        a.text(.04,.14 if ctr=='' else .05,f"{abs(r[angle]):.1f}°",color=colour,transform=a.transAxes,weight='bold')
    a.set(xlim=(-h,h),ylim=(-h,h),xlabel='East from each centre (m)')
    a.set_title(f"{h} m arms   /   Δ {r['delta']:.1f}°",loc='left')
for ax in axes:
    ax.set_aspect('equal')
    ax.set_axisbelow(True)
    ax.grid(color='#e2e9ed')
    ax.ticklabel_format(useOffset=False)
    ax.set_facecolor('#f6f9fa')
    for s in ax.spines.values(): s.set_visible(False)
fig.suptitle('GR4APP12   /   Same two points, different measurement scales',weight='bold',fontsize=14,x=.07,ha='left',color=navy)
fig.legend([Line2D([],[],color=c,lw=2.5) for c in [navy,orange]],['Hidden 100 m','Reconstructed 100 m'],loc='upper center',bbox_to_anchor=(.5,.93),ncol=2,frameon=False)
fig.subplots_adjust(top=.78,bottom=.135,left=.075,right=.975,wspace=.29)
fig.savefig('gates/195_inverse_arms.png',dpi=115)
