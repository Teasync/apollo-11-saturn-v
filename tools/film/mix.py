"""Mix one stereo exterior track and one exterior plus mission radio track.

Requires Python 3.10 or later, NumPy, and FFmpeg. All audio assets are
local. Float WAV data are recorded without a rate conversion. Output to a
scratch folder and retain the native resolution through video encoding.
"""
import argparse
import json
import math
import os
from pathlib import Path
import subprocess
import numpy as np

SR=48000
FFMPEG=os.getenv('FFMPEG','ffmpeg')
RECORDINGS=Path(__file__).resolve().parents[2]/'assets'/'film'/'radio'

def gain(db):
    return 10**(np.asarray(db)/20.)

def smooth(x):
    x=np.clip(x,0.,1.)
    return x*x*(3.-2.*x)

def level(x):
    return 20*np.log10(np.maximum(1e-10,np.abs(x)))

def seconds(t):
    return int(round(t*SR))

def eq(x,frequencies,db):
    # Linear phase mix EQ. Hann truncation keeps the impulse short enough
    # to use around cuts, and padding ensures no tail wraps to the start.
    m=2048
    f=np.fft.rfftfreq(m,1./SR)
    resp=np.interp(np.log(np.maximum(f,1)),np.log(frequencies),db)
    kernel=np.fft.fftshift(np.fft.irfft(gain(resp)))*np.hanning(m)
    block=65536-m
    h=np.fft.rfft(kernel,n=65536)
    out=np.zeros((len(x)+65536,x.shape[1]))
    for j in range(0,len(x),block):
        spectra=np.fft.rfft(x[j:j+block],n=65536,axis=0)
        out[j:j+65536]+=np.fft.irfft(h[:,None]*spectra,axis=0)
    return out[m//2:m//2+len(x)]

def cables(path,take,hz):
    # Approximate the spring release and cable snatch from the positions
    # of the attachment points in the C++ model. Neither the material
    # modes nor their levels were measured. Only the macro shot is close
    # enough to distinguish them from the vents.
    data=np.loadtxt(path,delimiter=',')
    offset=take['start']/hz
    scale=1./take['rate']
    output=np.zeros((seconds(4.),2))
    rng=np.random.default_rng(690716)
    def ring(time,level,pan,slow,note):
        p=seconds(time);length=seconds(.261);t=np.arange(length)/SR
        body=rng.normal(0.,.312,length)*np.exp(-755*t)
        for f,decay,mag in [(369.,48,.48),(785.,32.,.35),(1454.,57.,.24),(3142.,67.,.18),(5427.,126.,.11)]:
            body+=np.sin(2*np.pi*f*slow*note*t+rng.uniform(0.,np.pi))*np.exp(-decay*t)*mag
        body*=smooth(t/.00048)
        for ch in range(2):
            side=2*ch-1
            delay=round(14*(1.-pan*side))
            q=p+delay
            output[q:q+length,ch]+=body*(level*math.sqrt(1.+.874*pan*side))
    release=data[0,0]-(data[2,0]-data[0,0])
    for k in [0,1]:
        side=2*k-1
        slow=take['rate']**.245
        rows=data[data[:,1]==k]
        tension=rows[np.argmax(rows[:,4])]
        strike=scale*(release-take['met'])+.027
        snatch=scale*(tension[0]-take['met'])+.027
        ring(strike+.006*k,.082,side*.235,slow,1.+.089*k)
        ring(strike+.019+.002*k,.042,side*.266,slow,1.32)
        ring(snatch,.038*tension[4],side*.353,slow,.746)
        # The rope runs over the guide. Modulate friction by computed
        # payout speed, tapering as the camera frame moves off the cover.
        time=np.arange(len(output))/SR
        speed=np.interp(time,(rows[:,0]-take['met'])*scale,rows[:,3],left=0.,right=0.)
        friction=np.sqrt(np.clip(speed/11.,0.,1.))*rng.standard_normal(len(output))
        friction*=smooth((time-snatch+.05)/.29)*smooth((2.76-time)/.748)
        output[:,k]+=.0071*friction
    return seconds(offset),eq(output,[1,87,312,2713,6411,10980],[-40,-14,0,0,-14,-68])

def exterior(folder,info):
    handles=np.memmap(folder/'handles.f32',dtype='<f4',mode='r').reshape(-1,2)
    audio=np.zeros((seconds(info['duration']),2))
    # Equal-power camera-to-camera transitions in soundtrack seconds.
    # Negative values start blending before the corresponding cut. The
    # ground microphones retain their own true arrival times.
    fades={
        'Cryogenic vents':(-.376,.379),'Nose cover':(-.193,.237),'Count':(-.16,.308),
        'F-1 start':(-.09,.194),'Liftoff':(1.437,2.991),'First motion':(-.068,.184),
        'Lagoon':(-.107,.251),'Frost':(-.106,.217),'Clearing the tower':(-.096,.221),
        'Press site':(-.069,.583),'Flypast':(-.081,.146),'Pitch and roll':(-.146,.244),
        'From the causeway':(-.106,.337),'Sound barrier':(-.094,.279),
        'Maximum dynamic pressure':(-.163,.298),'Plume expansion':(-.18,.738),
    }
    takes=info['takes']
    fps=info['fps'];units=SR//fps
    assert SR%fps==0 and info['hz']==SR
    levels={
        'Cape Kennedy':-1.6,'Cryogenic vents':3.36,'Nose cover':.86,'Count':-2.,
        'F-1 start':.86,'Liftoff':3.13,'First motion':-.23,'Lagoon':1.08,'Frost':.46,
        'Clearing the tower':-.745,'Press site':1.1,'Flypast':-.83,'Pitch and roll':-.51,
        'From the causeway':1.8,'Sound barrier':.42,'Maximum dynamic pressure':1.46,
        'Plume expansion':2.18
    }
    for i,s in enumerate(takes):
        name=s['name']
        left,right=s['start']*units,s['end']*units
        head=fades.get(name,(-.184,.362)) if i else (0.,1.06)
        tail=fades.get(takes[i+1]['name'],(-.184,.362)) if i<len(takes)-1 else (-.61,0.)
        a=left+seconds(head[0]);b=right+seconds(tail[1])
        assert a>=left-info['pad']*units and b<=right+s.get('tail',info['pad'])*units, \
            f'Record longer audio handles for {name}'
        m=s['from']*units+a-left
        start=smooth(np.arange(b-a)/seconds(head[1]-head[0]))
        finish=smooth(np.arange(b-a)[::-1]/seconds(tail[1]-tail[0]))
        w=gain(levels.get(name,0.))*np.sin(.5*np.pi*start)*np.sin(.5*np.pi*finish)
        x=handles[m:m+b-a].astype(float)
        if i<5:
            x=eq(x,[1,28,92,202,449,1724,4528,9366,20514],[-52,-3,5.62,5.3,3.6,1.6,-.9,-2.61,-19])
        if name=='F-1 start':
            # Keep the pad rumble under the cut to the long lens. Roll
            # off the close microphone's treble first, then hand over to
            # the remote microphone as its delayed pressure front arrives.
            off=eq(x,[1,62,126,275,621,1210,2700,8200],[-2.7,-3.6,-4.15,-4.33,-4.62,-4.48,-4.82,-7.36])
            x+=smooth((np.arange(a,b)-right+seconds(.878))/seconds(.769))[:,None]*(off-x)
        if i>=5:
            x=eq(x,[1,18,31,56,96,133,347,645,1752,3590,5780,8211,11648,18500],
                  [-78,-4,.6,1.41,.528,.22,-.413,-.868,-.416,-1.082,-1.368,-1.39,-3.5,-29])
        audio[a:b]+=x*w[:,None]
        if name=='Nose cover':
            a,foley=cables(folder/'cables.csv',s,fps)
            audio[a:a+len(foley)]+=foley
    # Restore the genuine silence of vacuum after the final pressure tail.
    gate=seconds(52.)
    audio[gate:gate+SR*2]*=smooth(1.-np.arange(SR*2)/(SR*2))[:,None]
    audio[gate+2*SR:]=0.
    return audio

def radio(folder,length):
    dialog=np.zeros(length)
    for clip in json.loads((folder/'playlist.json').read_text()):
        p=folder/(clip['name']+'.flac')
        raw=subprocess.check_output([FFMPEG,'-loglevel','error','-i',str(p),'-f','f32le','-'])
        x=np.frombuffer(raw,dtype='<f4')
        assert len(x)==clip['length'] and clip['rate']==SR
        start=seconds(clip['film'])
        if clip['name']=='count':
            # The PA microphone begins mixing in natural engine sound
            # shortly after zero. Hold its level against the exterior track
            # and drop back as the camera cuts to the press area.
            t=start/SR+np.arange(len(x))/SR
            ride=np.interp(t,[8.46,13.1,16.,18.,21.45,23.37,26.,27.5,28.91,30.41,31.5,33.4],
                          [-1.08,-.63,.6,1.71,2.29,1.43,1.34,-3.,-.47,.36,2.282,2.16])
        else:ride=.0
        dialog[start:start+len(x)]+=x*gain(ride)
    return dialog

def limiter(x,ceiling=-1.74):
    # Stereo linked, offline 4 ms look-ahead and 62 ms exponential release.
    # Retain the real crest factor and avoid loudness pumping on the loops.
    hop=48
    assert len(x)%hop==0 and np.isfinite(x).all()
    peak=np.max(np.abs(x.reshape(-1,hop,2)),axis=(1,2))
    demand=np.minimum(.0,ceiling-level(peak))
    target=np.minimum.reduce([np.roll(demand,-i) for i in range(-1,6)])
    for i in range(1,len(target)):
        target[i]=min(target[i],target[i-1]*math.exp(-1./62.))
    envelope=np.convolve(np.pad(target,(3,3),mode='edge'),np.hanning(7)/3.,mode='valid')
    y=x*gain(np.interp(np.arange(len(x)),(np.arange(len(target))+.5)*hop,envelope))[:,None]
    # A single-sample correction is usually unnecessary. Apply it to the
    # full track if the interpolated control exceeds the guard value.
    peak=np.max(np.abs(y))
    if peak>gain(ceiling):y*=gain(ceiling)/peak
    print('Peak %5.2f dBFS, max reduction %5.2f dB, >1 dB %.2f s'%
          (level(np.max(np.abs(y))),-np.min(envelope),np.sum(envelope<-1.)/1000.))
    return y

def save(folder,name,x):
    filename=folder/(name+'.wav')
    subprocess.run([FFMPEG,'-y','-loglevel','error','-ar',str(SR),'-ac','2','-f','f32le','-i','-',
                    '-c:a','pcm_f32le',str(filename)],input=x.astype('<f4').tobytes(),check=True)
    print(filename)

def main():
    a=argparse.ArgumentParser(description=__doc__)
    a.add_argument('folder',type=Path)
    a.add_argument('--radio',type=Path,default=RECORDINGS)
    args=a.parse_args()
    meta=json.loads((args.folder/'takes.json').read_text())
    natural=exterior(args.folder,meta)
    assert len(natural)==120*SR
    save(args.folder,'exterior',limiter(natural))
    voice=radio(args.radio,len(natural))
    # A modest wideband duck under the countdown retains the weight of
    # the five engines. All cuts in space retain the original radio silences.
    t=np.arange(len(natural))/SR
    duck=np.interp(t,[0.,12.,14.2,15.41,17.317,18.314,22.6,23.54,25.34,26.206,27.74,30.4,31.37,33.,34.35],
                     [0.,0.,-1.2,-.4,-1.,-3.88,-3.64,-.55,-.08,-2.79,-1.17,-1.227,-4.372,-3.21,0.])
    combined=natural*gain(duck)[:,None]+voice[:,None]
    save(args.folder,'film',limiter(combined))
if __name__=='__main__':main()
