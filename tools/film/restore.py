"""Prepare the cut radio recordings used by the Apollo 11 film.

Read the unmodified MP3s from the directory supplied on the command
line. --fetch downloads missing material from the Apollo Flight Journal.
All edits are time cuts, gain rides, noise reduction and ordinary EQ.
No time stretching, word synthesis, or reconstructed voices.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import urllib.request
import numpy as np

HERE=Path(__file__).resolve().parent
ASSETS=HERE.parents[1]/'assets'
JOURNAL='https://www.apollojournals.org/afj/ap11fj/audio/'
SR=48000
FFMPEG=os.getenv('FFMPEG','ffmpeg')

# Each tuple gives a reel, source in/out (seconds), mix in-point in
# film seconds, desired active level (dBFS), and a section of adjacent
# recorder noise. The gain envelopes are fades at the cut boundaries.
# Leave the Quindar tones attached to the corresponding ground calls.
clips=[
    ('count', 'countdown', 0.,24.758, 8.46, -18.55, None, .007,.091),
    ('go-stage','0000000ag',133.627,137.845,45.818,-19.3,(132.03,133.343),.137,.251),
    ('stage','0000000ag',174.285,175.874,52.271,-20.76,(173.467,174.461),.256,.247),
    ('firing','0000000ag',176.737,178.786,54.018,-18.49,(175.98,176.82),.286,.482),
    ('skirt','0000000ag',202.721,204.594,59.823,-19.52,(201.424,202.694),.261,.342),
    ('tower','0000000ag',208.409,211.864,62.605,-19.32,(207.617,208.77),.413,.413),
    ('second','0000000ag',562.985,565.571,70.007,-18.56,(561.7,562.728),.476,.425),
    ('shutdown','0000000ag',710.387,711.641,77.201,-20.13,(711.534,712.411),.148,.371),
    ('go-tli','0022500',95.611,102.446,79.104,-19.53,(94.218,95.672),.372,.653),
    ('restart','0024020',240.278,242.452,86.087,-20.46,(239.012,240.519),.5,.645),
    ('go-sep','0030901',309.421,313.669,90.230,-20.12,(307.03,308.322),.223,.33),
    ('beauty','0031627ob',269.412,272.993,102.368,-19.68,(269.678,270.665),1.387,.173),
    ('docked','0032920',17.954,19.982,108.497,-18.93,(17.309,18.264),.277,.225),
    ('go-eagle','0041638',9.569,14.213,110.69,-20.23,(8.093,9.613),.291,.546),
]

def source_file(key,raw,fetch):
    if key=='countdown':return ASSETS/'countdown.mp3'
    name='a11_'+key+'.mp3'
    dest=raw/name
    if not dest.is_file():
        if not fetch:raise FileNotFoundError(f'{dest} is missing. Pass --fetch to download the recording.')
        raw.mkdir(exist_ok=True,parents=True)
        with urllib.request.urlopen(JOURNAL+name,timeout=90) as f:
            data=f.read()
        if len(data)<32000 or b'<html' in data[:300].lower():raise ValueError('No audio from '+name)
        dest.write_bytes(data)
    return dest

def decode(source,start,end):
    d=end-start
    # Decode from the beginning. Seek tables on the archival files can
    # have a small time bias. An output trim keeps the samples aligned.
    b=subprocess.check_output([FFMPEG,'-hide_banner','-loglevel','error','-i',str(source),
        '-ss',str(start),'-t',str(d),'-vn','-ac','1','-ar',str(SR),'-f','f32le','-'])
    x=np.frombuffer(b,dtype='<f4').astype(float)
    if abs(len(x)-SR*d)>.04*SR:raise ValueError(f'Incomplete source {source}')
    return x

def smooth(x):
    return np.clip(x,0.,1.)**2*(3.-2.*np.clip(x,0.,1.))

def gain(db):
    return 10.**(np.asarray(db)/20.)

def amp(x):
    return 20.*np.log10(np.abs(x)+1e-12)

def blur(a,axis,times=1):
    for _ in range(times):
        v=np.swapaxes(a,0,axis)
        e=np.concatenate((v[:1],v,v[-1:]),axis=0)
        a=np.swapaxes(.25*(e[2:]+e[:-2])+.5*v,0,axis)
    return a

def remove_tape(x,bed,label):
    # Weighted overlap-add, 42.7 ms windows, 75% overlap.
    n=2048
    hop=512
    window=np.hanning(n)
    def spec(samples):
        frames=np.lib.stride_tricks.sliding_window_view(samples,n)[::hop]
        return np.fft.rfft(frames*window,axis=-1)
    frames=spec(np.pad(x,(n,n)))
    f=np.fft.rfftfreq(n,1/SR)
    if bed is not None:
        power=np.abs(frames)**2
        floor=np.abs(spec(bed))**2
        floor=blur(np.median(floor,axis=0),0)/np.log(2.)
        # Use time- and frequency-smoothed powers. A small stationary
        # residue sounds much less distracting than fluctuating holes.
        # Pool the noise and the signal over the same frequency bands.
        # Taking this ratio after smoothing avoids isolated chirps in room
        # tone. Use broader bands for the much noisier onboard recorder.
        cabin=label=='beauty'
        bands=13 if cabin else 5
        local=blur(blur(power,0,3),1,bands)
        baseline=blur(floor,0,bands)
        snr=local/(baseline+1.e-12)
        minimum=gain(-18.1 if cabin else -8.2)
        knee=3.27 if cabin else 2.29
        mask=(snr*snr)/(snr*snr+knee*knee)
        att=minimum+(1.-minimum)*blur(blur(mask,0,4),1,4)
        frames*=att
    else:
        cabin=False
    lo,hi=(114.,5880.) if label=='count' else ((205.,3543.) if cabin else (192.,3940.))
    response=1/np.sqrt((1.+(lo/np.maximum(1.,f))**6)*(1.+(f/hi)**10))
    # Mild presence lift for intelligibility with the engines running.
    response*=gain((1.7 if label=='count' else .71)*np.exp(-.5*((f-1944.)/910.)**2))
    if label=='docked':
        response*=gain(-2.2*smooth((f-1822.)/1115.))
    data=np.fft.irfft(frames*response,n=n,axis=-1)
    out=np.zeros(len(x)+2*n)
    weight=np.zeros_like(out)
    for j,row in enumerate(data):
        sl=slice(j*hop,j*hop+n)
        out[sl]+=window*row
        weight[sl]+=window**2
    return out[n:n+len(x)]/weight[n:n+len(x)]

def ride(x,target,attack,release):
    hop=480
    power=np.mean(np.pad(x**2,(0,(-len(x))%hop)).reshape(-1,hop),axis=1)
    # Mean energy around each syllable. Let pauses fall away naturally.
    envelope=np.convolve(power,np.ones(11)/11.,mode='same')
    db=.5*amp(envelope)
    anchor=np.percentile(db,81)
    gain_db=target-anchor-.36*np.clip(db-anchor,-3.,12.)
    v=blur(gain_db,0,4)
    t=np.arange(len(x))/SR
    fade=smooth(t/attack)*smooth((len(x)/SR-t)/release)
    return x*fade*gain(np.interp(t,(np.arange(len(v))+.5)*hop/SR,v))

def main():
    a=argparse.ArgumentParser(description=__doc__)
    a.add_argument('raw',type=Path)
    a.add_argument('--fetch',action='store_true')
    a.add_argument('--dest',type=Path,default=ASSETS/'film'/'radio')
    args=a.parse_args()
    args.dest.mkdir(exist_ok=True,parents=True)
    info=[]
    for name,key,begin,end,cut,level,noise,attack,release in clips:
        path=source_file(key,args.raw,args.fetch)
        lo=min(begin,noise[0] if noise else begin)
        hi=max(end,noise[1] if noise else end)
        raw=decode(path,lo,hi)
        clip=lambda a,b:raw[round(SR*(a-lo)):round(SR*(b-lo))]
        x=clip(begin,end)
        bed=clip(*noise) if noise else None
        # Brief gain dips over isolated recorder ticks. Preserve the keying
        # noise itself and only reduce the high crest factors of these pops.
        t=begin+np.arange(len(x))/SR
        for when in (137.644,175.466,177.173,202.966,211.086,211.553,563.248) if key=='0000000ag' else ():
            if begin<when<end:
                x=x*gain(-14.9*smooth((.013-np.abs(t-when))/.009))
        cleaned=remove_tape(x,bed,name)
        y=ride(cleaned,level,attack,release)
        if name=='go-eagle':
            # Match the first transmission tone to the end tone.
            y*=gain(-4.21*smooth((10.302-t)/.087))
        print('%-11s %7.3f–%7.3f  peak %5.2f, mean %5.2f'%(name,cut,cut+len(x)/SR,
              amp(max(abs(y))),amp(np.sqrt(np.mean(y*y)))))
        if max(abs(y))>.943:y*=.943/max(abs(y))
        output=args.dest/(name+'.flac')
        subprocess.run([FFMPEG,'-hide_banner','-loglevel','error','-y','-f','f32le',
            '-ar',str(SR),'-ac','1','-i','-','-sample_fmt','s32','-compression_level','8',str(output)],
            input=y.astype('<f4').tobytes(),check=True)
        info.append(dict(name=name,reel=path.name,sha256=hashlib.sha256(path.read_bytes()).hexdigest(),
                         source=begin,film=cut,length=len(x),rate=SR))
    (args.dest/'playlist.json').write_text(json.dumps(info,indent=2)+'\n')

if __name__=='__main__':main()
