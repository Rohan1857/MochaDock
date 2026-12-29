# Soft felt-piano sounds with a lofi feel: warm, slightly wobbly, a little room. Made from scratch, nothing sampled.
import numpy as np, os, sys
from scipy.signal import butter, sosfilt, fftconvolve
from scipy.io import wavfile
R=44100; rng=np.random.default_rng(7)
def note(m,dur,vel=1.0):
    f=440*2**((m-69)/12); n=int(dur*R); t=np.arange(n)/R; out=np.zeros(n); B=.0004*(f/262)**1.2
    for det in(-.35,.35):                                    # two strings, a touch apart
        for k in range(1,13):
            fk=k*f*np.sqrt(1+B*k*k)+det*k*.35
            if fk>9000: break
            a=vel*np.exp(-.42*(k-1))*(1 if k!=7 else .3); d=1.5+.85*k*(f/330)**.5
            out+=a*(.72*np.exp(-d*1.9*t)+.28*np.exp(-d*.55*t))*np.sin(2*np.pi*fk*t+rng.uniform(0,.6))
    out*=np.minimum(1,t/.006)*np.minimum(1,(n-np.arange(n))/(R*.12))
    th=rng.normal(size=n)*np.exp(-t*85); out+=.10*vel*sosfilt(butter(2,520,'low',fs=R,output='sos'),th)*6   # felt hammer
    return out
def lofi(x,wet=.2):
    n=len(x); t=np.arange(n)/R; i=np.arange(n)+R*(.00045*np.sin(2*np.pi*.9*t)+.00010*np.sin(2*np.pi*6.1*t)); x=np.interp(i,np.arange(n),x)   # old tape
    x=np.concatenate([x,np.zeros(int(.55*R))]); m=int(.7*R); s=[]
    for _ in range(2):
        r=rng.normal(size=m)*np.exp(-np.arange(m)/R*6.5); r[:int(.009*R)]=0; r=sosfilt(butter(2,[180,2600],'band',fs=R,output='sos'),r); s.append(fftconvolve(x,r/np.sqrt((r**2).sum()))[:len(x)])
    y=np.stack([x+wet*q for q in s],1); y=sosfilt(butter(2,3400,'low',fs=R,output='sos'),y,axis=0); y=sosfilt(butter(1,70,'high',fs=R,output='sos'),y,axis=0)
    y=np.tanh(y/np.abs(y).max()*1.25); e=int(.25*R); y[-e:]*=np.linspace(1,0,e)[:,None]**1.5; return y
def make(seq):
    end=max(a+d for _,a,d,_ in seq); b=np.zeros(int(end*R)+10)
    for m,a,d,v in seq: s=int(a*R); q=note(m,d,v); b[s:s+len(q)]+=q
    return lofi(b)
# (note, start, length, strength): pentatonic / major 9 colours, the warm anime-ending feel
S={
 'Notification':([(64,0,1.3,.5),(71,.0,1.3,.55),(76,.13,1.3,.8),(78,.30,1.4,.7)],.30),
 'Message':([(74,0,1.0,.7),(78,.12,1.2,.75)],.28),
 'Info':([(66,0,1.1,.45),(73,.03,1.1,.7)],.24),
 'Warning':([(67,0,1.2,.5),(71,.02,1.2,.55),(66,.20,1.3,.6)],.28),
 'Error':([(52,0,1.3,.7),(59,.02,1.3,.6),(62,.05,1.3,.5)],.30),
 'Plug in':([(62,0,.9,.6),(69,.09,.9,.65),(74,.18,1.2,.75)],.26),
 'Unplug':([(74,0,.8,.65),(69,.09,.9,.6),(62,.18,1.2,.65)],.26),
 'Permission':([(55,0,1.6,.6),(62,.05,1.6,.55),(66,.10,1.6,.55),(69,.15,1.6,.6)],.28),
 'Reminder':([(71,0,1.0,.7),(74,.16,1.0,.7),(69,.32,1.0,.65),(66,.48,1.5,.7)],.30),
 'Low battery':([(66,0,1.1,.6),(64,.18,1.1,.6),(59,.36,1.5,.65)],.30),
 'Welcome':([(43,0,2.4,.6),(50,.06,2.4,.5),(59,.12,2.3,.55),(66,.18,2.3,.6),(69,.42,2.0,.6),(74,.62,2.0,.7),(78,.86,1.9,.6)],.32)}
out,demo=sys.argv[1:3]; D=[]
for k,(q,p) in S.items():
    y=make(q); y=y/np.abs(y).max()*p; wavfile.write(os.path.join(out,k+'.wav'),R,(y*32767).astype(np.int16)); D+=[y,np.zeros((int(.35*R),2))]; print(f'{k}: {len(y)/R:.1f} s, peak {np.abs(y).max():.2f}, {os.path.getsize(os.path.join(out,k+".wav"))//1024} KB')
wavfile.write(demo,R,(np.concatenate(D)*32767).astype(np.int16))
