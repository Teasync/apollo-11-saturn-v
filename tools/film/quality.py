"""Compare an SDR film to the corresponding UHD stills using FFmpeg and VMAF."""
from argparse import ArgumentParser
from pathlib import Path
import json
import subprocess
from tempfile import TemporaryDirectory

import numpy as np
from encode import PROGRAM, FPS, video


def main():
    parser=ArgumentParser(description=__doc__)
    parser.add_argument('frames',type=Path)
    parser.add_argument('file',type=Path)
    parser.add_argument('--first',type=int,default=0)
    parser.add_argument('--last',type=int,help='exclusive')
    parser.add_argument('--height',type=int,choices=[720,1080,2160],default=1080,
                        help='common viewing resolution, can exceed input height')
    parser.add_argument('--json',type=Path)
    a=parser.parse_args()
    edit=json.loads((a.frames/'film.json').read_text())['edit']
    first=a.first
    end=a.last if a.last is not None else edit[-1]['end']
    if not 0<=first<end<=edit[-1]['end']:parser.error('Invalid frame range')
    n=end-first
    profile={720:'web',1080:'web1080',2160:'master'}[a.height]
    args=video(profile,None,2,None,None,None)
    reference=args[args.index('-vf')+1]
    target=f'scale=-2:{a.height}:flags=lanczos+accurate_rnd,format=yuv420p'
    clock=f'settb=1/{FPS},setpts=N'
    model='model=version=vmaf_4k_v0.6.1:' if a.height==2160 else ''
    # Fix the log name inside a unique temporary directory so even a path
    # with colons, quotes or commas cannot turn into filter arguments.
    graph=(f'[0:v]{target},{clock}[test];[1:v]{reference},{clock}[ref];'
           f'[test][ref]libvmaf={model}log_path=score.json:log_fmt=json:n_threads=2:shortest=1[out]')
    cmd=[PROGRAM,'-nostdin','-xerror','-loglevel','error','-filter_complex_threads','2',
         '-threads','2','-i',str(a.file.resolve()),'-threads','2','-framerate',str(FPS),
         '-start_number',str(first),'-i',str(a.frames.resolve()/'%05d.png'),'-filter_complex',graph,
         '-map','[out]','-frames:v',str(n),'-f','null','-']
    with TemporaryDirectory() as tmp:
        subprocess.run(cmd,cwd=tmp,check=True)
        raw=(Path(tmp)/'score.json').read_text()
    metrics=json.loads(raw)
    data=np.array([v['metrics']['vmaf'] for v in metrics['frames']])
    if len(data)!=n or not np.isfinite(data).all():raise ValueError('Incomplete comparison')
    if a.json:a.json.write_text(raw)
    print(a.file.name,len(data),'frames at',a.height,'mean',round(float(data.mean()),3),
          'min p1 p5 p50 max',np.percentile(data,[0,1,5,50,100]),'low frame',first+int(np.argmin(data)))
    for shot in edit:
        left,right=max(shot['start']-first,0),min(shot['end']-first,n)
        if left>=right:continue
        part=data[left:right]
        print('%02d %-26s %.2f / %.2f low at %d'%(
            shot['id'],shot['name'],part.mean(),part.min(),left+first+np.argmin(part)))


if __name__=='__main__':main()
