#!/usr/bin/env python3
"""Encode a frozen frame sequence and the synchronized sound mixes.

Usage
    python3 tools/film/encode.py /scratch/master /scratch/mix Apollo-11.mp4

Use --profile hd for a lighter version. Use --profile prores with a .mov
output for the full chroma editing master. --profile hdr reads a separate
PQ plate sequence. Local AVC and HEVC files have a second
stereo track, optional subtitles and seekable chapters. For short tests
--first and --last specify a half-open range of zero-based picture frames.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile
from tracks import reserved_title, label_tracks

HERE=Path(__file__).resolve().parent
ASSETS=HERE.parents[1]/'assets'/'film'
PROGRAM=os.environ.get('FFMPEG','ffmpeg')
FPS=24
TITLE='Apollo 11 · Saturn V'
DESCRIPTION='From Launch Complex 39A through extraction of Eagle. Independent simulation with original NASA mission recordings.'
chapters=[
    ('Cape Kennedy','Countdown at Pad 39A'),
    ('F-1 start','Ignition and liftoff'),
    ('Frost','Tower clearance'),
    ('Flypast','Flyby and roll'),
    ('From the causeway','Mach 1 and maximum dynamic pressure'),
    ('Plume expansion','First-stage cutoff and staging'),
    ('Interstage','Interstage and tower jettison'),
    ('S-II separation and S-IVB ignition','Third-stage ignition'),
    ('Cutoff','Earth parking orbit'),
    ('Restart','Translunar injection'),
    ('Adapter release','Separation and transposition'),
    ('Eagle in the adapter','Approach and docking'),
    ('Extraction','Lunar module extraction')
]
names={
    'Cape Kennedy':'Launch Complex 39A',
    'Count':'Final countdown',
    'F-1 start':'F-1 engine startup',
    'Frost':'Frost breaking away in the exhaust',
    'Lagoon':'Across the lagoon',
    'Pitch and roll':'Pitch and roll program',
    'From the causeway':'Condensation as the Saturn V approaches Mach 1',
    'Center engine cutoff':'S-IC center engine cutoff',
    'Staging and S-II ignition':'S-IC separation and S-II ignition',
    'Interstage':'Interstage separation',
    'Escape tower':'Launch escape tower jettison',
    'Second stage':'Five J-2 engines',
    'Cutoff':'S-IVB cutoff',
    'Parking orbit':'Earth parking orbit',
    'Restart':'S-IVB restart',
    'Adapter release':'Columbia separates from the S-IVB',
    'Transposition':'Columbia turns to face Eagle',
    'Extraction':'Eagle separates from the S-IVB',
}
def timestamp(t):
    s,ms=divmod(round(t*1000),1000)
    m,sec=divmod(s,60)
    return f'{m//60:02}:{m%60:02}:{sec:02},{ms:03}'

def timecode(t):
    s,dec=divmod(round(abs(t)*100),100)
    m,sec=divmod(s,60)
    return f'T{"−" if t<0 else "+"}{m//60:02}:{m%60:02}:{sec:02}.{dec:02}'

def srt(text,first,last):
    def parse(t):
        h,m,s,ms=map(int,re.split('[,:]',t))
        return (h*60+m)*60+s+ms/1000
    for cue in text.strip().split('\n\n'):
        n,times,body=cue.split('\n',2)
        start,end=map(parse,times.split(' --> '))
        if start>=last or end<=first:continue
        yield max(first,start)-first,min(last,end)-first,body

def subtitles(path,cues):
    lines=[f'{i}\n{timestamp(a)} --> {timestamp(b)}\n{text}\n'
           for i,(a,b,text) in enumerate(cues,1) if b-a>.02]
    path.write_text('\n'.join(lines)+'\n')
    return bool(lines)

def write_metadata(edit,first,last,out):
    s,e=first/FPS,last/FPS
    cc=out/'captions.srt'
    guide=out/'guide.srt'
    captioned=subtitles(cc,srt((ASSETS/'captions.srt').read_text(),s,e))
    notes=[]
    for shot in edit:
        if shot['end']<=first or shot['start']>=last:continue
        t0=max(first,shot['start'])
        start=t0/FPS-s
        end=min(last,shot['end'])/FPS-s
        label=names.get(shot['name'],shot['name'])
        # The identifier marks the start of each shot. The actual MET of
        # every exposure is also retained in the corresponding manifest.
        body=label+'\n'+timecode(shot['t0'])
        notes.append((start,end,body))
    subtitles(guide,notes)
    meta=out/'chapters.txt'
    short=first>0 or last!=edit[-1]['end']
    title=TITLE+(' · Preview' if short else '')
    description='Excerpt from the Apollo 11 launch simulation.' if short else DESCRIPTION
    lines=[';FFMETADATA1','title='+title,'comment='+description,'genre=Simulation']
    offsets={shot['name']:shot['start'] for shot in edit}
    pairs=[(offsets[name],title) for name,title in chapters]+[(edit[-1]['end'],'')]
    for (begin,title),(end,_) in zip(pairs,pairs[1:]):
        if begin>=last or end<=first:continue
        lines+=['[CHAPTER]','TIMEBASE=1/24',f'START={max(0,begin-first)}',
                f'END={min(last,end)-first}','title='+title]
    meta.write_text('\n'.join(lines)+'\n')
    return meta,[(cc,'English captions'),(guide,'Mission time at each cut')] if captioned else [(guide,'Mission time at each cut')]

def video(profile,level,threads,crf,rate,preset):
    mode={
        'master':(2160,13,186,'slow','5.1'),
        'hd':(1080,14,40,'slow','4.1'),
        'web':(720,20,6,'slow','3.1'),
        'web1080':(1080,17,12,'slow','4.1'),
        'prores':(2160,0,0,'','')
    }
    h,rf,mb,quality,level0=mode[profile]
    mezzanine=profile=='prores'
    scale=f'scale=w=-2:h={h}:flags=lanczos+accurate_rnd+full_chroma_int:out_color_matrix=bt709:in_range=full:out_range=tv'
    pix='yuv444p10le' if mezzanine else 'yuv420p'
    filt=scale+',format='+pix+',setparams=range=tv:colorspace=bt709:color_primaries=bt709:color_trc=bt709'
    args=['-filter_threads','2','-vf',filt,'-pix_fmt',pix,'-color_range','tv','-colorspace','bt709',
          '-color_primaries','bt709','-color_trc','bt709','-threads:v',str(threads)]
    if mezzanine:
        args+=['-c:v','prores_ks','-profile:v','4','-alpha_bits','0']
    else:
        speed=rate or mb
        args+=['-c:v','libx264','-preset',preset or quality,'-crf',str(crf if crf!=None else rf),
               '-maxrate',f'{speed}M','-bufsize',f'{int(1.5*speed)}M','-tune','film',
               '-profile:v','high','-level:v',level or level0,'-g','48','-keyint_min','1',
               '-x264-params','colorprim=bt709:transfer=bt709:colormatrix=bt709:open-gop=0']
    return args

def encode(a,work):
    manifest=json.loads((a.frames/'film.json').read_text())
    edit=manifest['edit']
    w,h,fps=[manifest['recipe'][k] for k in ['width','height','fps']]
    if (w,h,fps)!=(3840,2160,FPS):raise ValueError('This encoder requires a 4K 24 fps negative')
    first,last=a.first,a.last or edit[-1]['end']
    assert 0<=first<last<=edit[-1]['end']
    pq=a.profile=='hdr'
    if pq:
        from hdr import delivery
        assert manifest['recipe']['format']=='pqa'
    entries={r['n']:r for r in map(json.loads,(a.frames/'frames.ndjson').read_text().splitlines())}
    for n in range(first,last):
        p=a.frames/(f'{n:05}.pqa' if pq else f'{n:05}.png')
        if n not in entries or p.stat().st_size!=entries[n]['bytes']:
            raise RuntimeError(f'Incomplete frame {n}')
        if a.hash and hashlib.sha256(p.read_bytes()).hexdigest()!=entries[n]['hash']:
            raise RuntimeError(f'Bad checksum at {n}')
    meta,tracks=write_metadata(edit,first,last,work)
    ismov=a.profile=='prores'
    assert a.dest.suffix.lower()==('.mov' if ismov else '.mp4')
    # An editorial MOV carries one 24-bit stereo mix. This avoids an
    # enabled legacy QuickTime text track on the picture and two overlaid
    # soundtracks when imported directly into an editor.
    single=ismov or a.profile in ('web','web1080')
    temp=work/('picture'+a.dest.suffix)
    # A hard termination can never leave a half-written video in place
    # of the last approved delivery.
    cmd=[PROGRAM,'-hide_banner','-loglevel','warning','-nostdin','-stats','-stats_period','30',
         '-xerror','-y','-threads','3']
    if pq:cmd+=delivery.raw_input()
    else:cmd+=['-framerate',str(FPS),'-start_number',str(first),'-i',str(a.frames/'%05d.png')]
    audio=['film'] if single else ['film','exterior']
    for name in audio:
        cmd+=['-ss',str(first/FPS),'-i',str(a.mix/(name+'.wav'))]
    ix=len(audio)+1
    cmd+=['-f','ffmetadata','-i',str(meta)]
    if single:tracks=[]
    for file,label in tracks:cmd+=['-f','srt','-i',str(file)]
    cmd+=['-map','0:v:0']
    for j in range(len(audio)):cmd+=['-map',f'{j+1}:a:0']
    for j in range(len(tracks)):cmd+=['-map',f'{ix+1+j}:s:0']
    cmd+=['-map_metadata',str(ix),'-map_chapters',str(ix) if not single else '-1']
    cmd+=delivery.settings(a,first,last) if pq else video(a.profile,a.level,a.threads,a.crf,a.rate,a.preset)
    if ismov:cmd+=['-c:a','pcm_s24le']
    else:
        cmd+=['-c:a','aac','-b:a',{'web':'160k','web1080':'192k','hd':'320k','master':'320k','hdr':'320k'}[a.profile]]
        forced=[(s['start']-first)/FPS for s in edit if first<=s['start']<last]
        if forced:cmd+=['-force_key_frames',','.join(f'{v:.8f}' for v in forced)]
    # Fade only the exposed edges of an excerpt. The full program already
    # has its own lead-in and final fade in the 48 kHz mix.
    fades=[]
    fade=min(.27,(last-first)/FPS*.25)
    if first:fades.append(f'afade=t=in:d={fade:.6f}')
    if last<edit[-1]['end']:fades.append(f'afade=t=out:st={(last-first)/FPS-fade:.6f}:d={fade:.6f}')
    if fades:cmd+=['-af',','.join(fades)]
    cmd+=['-ar','48000','-ac','2']
    labels=[]
    def title(label):
        labels.append(label)
        return label if single or ismov else reserved_title(label)
    for j,name in enumerate(audio):
        label='Flight audio and NASA radio' if j==0 else 'Exterior sound only'
        cmd+=[f'-metadata:s:a:{j}','handler_name='+label,f'-metadata:s:a:{j}','title='+title(label),
              f'-metadata:s:a:{j}','language='+('eng' if j==0 else 'zxx'),
              f'-disposition:a:{j}','default' if j==0 else '0']
    if tracks:cmd+=['-c:s','mov_text']
    for j,(_,label) in enumerate(tracks):
        cmd+=[f'-metadata:s:s:{j}','handler_name='+label,f'-metadata:s:s:{j}','title='+title(label),
              f'-metadata:s:s:{j}','language=eng',f'-disposition:s:{j}','0']
    cmd+=['-video_track_timescale','24000','-movflags','+faststart+write_colr',
          '-t',str((last-first)/FPS),str(temp)]
    print(f'Encoding {last-first} frames to {a.dest} at {FPS} fps',flush=True)
    if pq:delivery.pipe(a.frames,first,last,cmd)
    else:subprocess.run(cmd,check=True)
    if not single and not ismov:label_tracks(temp,labels)
    os.replace(temp,a.dest)
    print(a.dest,a.dest.stat().st_size,'bytes',flush=True)

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for key in ['frames','mix','dest']:p.add_argument(key,type=Path)
    p.add_argument('--profile',choices=['master','hd','web','web1080','prores','hdr'],default='master')
    p.add_argument('--threads',type=int,default=8)
    p.add_argument('--crf',type=float)
    p.add_argument('--rate',type=int,help='maximum encoder rate in Mb/s')
    p.add_argument('--preset',help='override AVC or HEVC preset')
    p.add_argument('--level',help='override AVC or HEVC level')
    p.add_argument('--first',type=int,default=0)
    p.add_argument('--last',type=int)
    p.add_argument('--hash',action='store_true',help='recheck frame hashes')
    a=p.parse_args()
    with tempfile.TemporaryDirectory(prefix='.encode-',dir=a.dest.parent) as work:
        encode(a,Path(work))
