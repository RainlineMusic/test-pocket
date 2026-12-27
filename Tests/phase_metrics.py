"""Offline only, from repo root (NumPy and SciPy):
g++ -O3 -std=c++17 Tests/phase_lab.cpp -o /tmp/phase_lab
/tmp/phase_lab 12493 > /tmp/phase.bin
python3 Tests/phase_metrics.py /tmp/phase.bin
Use 42 for development or 838 stress for two hits.
Rows 0..5: matched, near, sweep, saturation, note change, detuned.
Columns: off, rotation, recovery, hybrid. Metric: mean absolute dB
error vs uncorrelated energy of key + unmodified ducked bass below 120 Hz.
25 ms windows from 25 to 175 ms; both signals above -25.23 dB mean square.
"""
import numpy as np
from scipy.signal import butter,sosfilt
import sys
a=np.memmap(sys.argv[1],dtype='f',mode='r').reshape(-1,12000,7)
stats=[]
correlations=[]
for group,z in enumerate(np.array_split(a,24)):
 q=z[:,:,0,None]; y=z[:,:,3:]
 x=np.concatenate([q,y,q+y],2)
 l=sosfilt(butter(3,120,fs=48000,output='sos'),x,axis=1)
 rms=lambda u:np.mean(u.reshape(len(z),10,1200,-1)**2,axis=2)
 p=rms(l); total=p[:,:,5:]; ref=p[:,:,0,None]+p[:,:,1,None]
 db=lambda x:10*np.log10(x+1e-10)
 err=db(total)-db(ref)
 keep=(p[:,:,0]>.003)&(p[:,:,1]>.003)&(np.arange(10)>0)&(np.arange(10)<7)
 for i in range(len(z)):
  if keep[i].any():
   d=err[i,keep[i]]
   # Also test the sign directly. Lowering bass alone is not alignment.
   qk=p[i,keep[i],0,None]; yk=p[i,keep[i],1:5]
   correlations.append((total[i,keep[i]]-qk-yk)/(2*np.sqrt(qk*yk+1.e-24)))
   stats.append(np.stack([np.mean(abs(d),0),d.min(0),d.max(0),db((x[i,:,5:]**2).max(0)),db(p[i,keep[i],1:5].sum(0)/p[i,keep[i],1,None].sum(0)),np.full(4,(group*len(z)+i)%6)]))
c=np.concatenate(correlations)
print("Strongly negative windows:",(c<-.7).sum(0),"of",len(c))
print("Originally negative, now positive:",(c[c[:,0]<-.7]>0).sum(0))
print("Originally positive, now negative:",(c[c[:,0]>.7]<0).sum(0))
a=np.array(stats)
for j in range(7):
 b=a if j==6 else a[a[:,5,0]==j]
 print(j,len(b),np.round(b[:,0].mean(0),2))
for m in range(4):
 d=a[:,0,m]-a[:,0,0];pk=a[:,3,m]-a[:,3,0]
 print(m,'holes<-3',sum(a[:,1,m]<-3),'win/loss .25',sum(d<-.25),sum(d>.25),'peak+1',sum(pk>1),'peak max',pk.max().round(2),'bass p5',np.percentile(a[:,4,m],5).round(2),'worst',d.max().round(2))
