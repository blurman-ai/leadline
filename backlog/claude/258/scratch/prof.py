import numpy as np,matplotlib,sys;matplotlib.use("Agg")
import matplotlib.pyplot as plt
sx,sy=139687.5406,139687.3877
R=np.array([[float(q) for q in l.split()[2:]] for l in open("/tmp/rev258/prof_AU.txt") if l.split()[1]=="0"])
S=np.loadtxt("scratch/255/out/AU5HIN01.snd",ndmin=2);X=R[:,1]/sx;Y=R[:,2]/sy
off=[]
for x,y,z in S[:,:3]:
    d=np.hypot(X-x,Y-y);i=d.argmin()
    if d[i]<50 and z>0:off.append((R[i,0],z,d[i]))
off=np.array(off)
fig,ax=plt.subplots(figsize=(17,6.5))
ax.fill_between(R[:,0],R[:,4],0,color="#d62728",alpha=.18);ax.plot(R[:,0],R[:,4],color="#d62728",lw=1.6,label="продукт сейчас")
ax.plot(R[:,0],R[:,5],color="#1f5fa8",lw=2.6,label="продукт с линией посередине")
n=off[:,2]<=12
ax.scatter(off[n,0],off[n,1],s=70,color="k",zorder=5,label="промер у середины (до 12 м)");ax.scatter(off[~n,0],off[~n,1],s=70,fc="white",ec="k",zorder=5,label="промер в стороне")
ax.invert_yaxis();ax.set_ylim(7,-.4);ax.set_xlabel("вдоль реки от верховья к морю, м",fontsize=12);ax.set_ylabel("глубина, м",fontsize=12);ax.legend(fontsize=12,loc="lower left");ax.grid(alpha=.3)
ax.set_title("Дно реки по середине русла",fontsize=17);fig.tight_layout();fig.savefig("/tmp/rev258/prof.png",dpi=80)
d=R[:,5];print("with line min %.2f median %.2f max %.2f | product median %.2f"%(d.min(),np.median(d),d.max(),np.median(R[:,4])))
loc=[(round(R[i,0]),round(d[i],2)) for i in range(5,len(d)-5) if d[i]==d[i-5:i+6].min()];print("shallow places",loc[:40])
