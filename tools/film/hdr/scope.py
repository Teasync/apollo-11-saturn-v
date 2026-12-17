"""Measure scene highlights and shadow detail before and after HEVC coding.

Luminance is photometric Y in linear Rec. 2020. MaxCLL/MaxFALL use the
brightest *channel* per pixel, so read them separately from the Y statistics.
This tool decodes the same 16-bit RGB transport as the encoder. It audits the
plates in strips and reads a single frame at a time from the finished film.
"""
import argparse
import json
import os
from pathlib import Path
import subprocess
import numpy as np
from delivery import WIDTH, HEIGHT, FPS, PLATES

PROGRAM=os.environ.get('FFMPEG','ffmpeg')
INVERSE=('zscale=matrixin=2020_ncl:rangein=limited:primariesin=2020:transferin=smpte2084:'
         'matrix=gbr:range=full:primaries=2020:transfer=smpte2084:chromalin=left:'
         'filter=spline36,format=gbrp16le')


def rgb(command):
    raw=subprocess.check_output(list(map(str,command)))
    return np.frombuffer(raw,dtype='<u2').reshape(3,HEIGHT,WIDTH)


def from_film(movie,number):
    # Seek to a fraction before presentation, so a rounded microsecond
    # cannot select the next frame at frame rates with repeating decimals.
    t=max(0,number/FPS-.000020)
    return rgb([PROGRAM,'-v','error','-xerror','-nostdin','-filter_threads','2','-threads','3',
                '-ss',f'{t:.6f}','-i',movie,'-map','0:v:0','-an','-sn','-frames:v','1',
                '-vf',INVERSE,'-f','rawvideo','-threads','1','pipe:1'])


def lookup():
    levels=(np.arange(65536,dtype='d')/65535)**(32/2523)
    return 10000*(np.maximum(0,levels-3424/4096)/(2413/128-2392/128*levels))**(16384/2610)


LUT=lookup()


def scope(image):
    high=average=0.
    light=np.empty((HEIGHT,WIDTH),np.float32)
    for y in range(0,HEIGHT,90):
        g,b,r=LUT[image[:,y:y+90]]
        c=np.maximum(np.maximum(r,g),b)
        high=max(high,c.max())
        average+=c.sum()
        light[y:y+90]=.2627*r+.6780*g+.0593*b
    # Report fractions of frame area, including the actual luminous core.
    measures={'max_channel':float(high),'mean_max_channel':float(average/light.size),
              'mean_Y':float(light.mean(dtype=np.float64)),'peak_Y':float(light.max()),
              'under_0.01':float(np.mean(light<.01))}
    for v in [100,203,400,600,900,990]:
        measures['above_'+str(v)]=float(np.mean(light>v))
    for p,q in zip([50,90,99,99.9],np.percentile(light,[50,90,99,99.9])):
        measures['p'+str(p)]=float(q)
    return measures


def compare(image,film):
    # Histogram of absolute code differences independent of picture content.
    # Use a signed conversion to avoid unsigned wrap at the black pedestal.
    bins=np.zeros(65536,np.int64)
    for y in range(0,HEIGHT,90):
        diff=image[:,y:y+90].astype(np.int32)-film[:,y:y+90]
        bins+=np.bincount(np.abs(diff).ravel(),minlength=len(bins))
    scale=1023/65535
    return {'mean_abs_PQ_10bit':float(scale*np.dot(np.arange(len(bins)),bins)/bins.sum()),
            'p99_abs_PQ_10bit':float(scale*np.searchsorted(bins.cumsum(),bins.sum()*.99))}


def measure(n,args):
    src=rgb([PLATES,'rgb',WIDTH,HEIGHT,args.frames/f'{n:05}.pqa'])
    stats=scope(src)
    # Small tolerances for rounding expanded codes to the 16-bit exchange format.
    stored=json.loads((args.frames/f'{n:05}.json').read_text())
    for field,key in [('peak','max_channel'),('fall','mean_max_channel'),('average','mean_Y')]:
        if abs(stats[key]-stored[field])>max(.003,.0001*stored[field]):
            raise ValueError(f'Frame {n} {field} differs from plate record')
    out={'frame':n,'source':stats}
    info=(f'{n:4d}  Y mean {stats["mean_Y"]:6.1f}  peak {stats["peak_Y"]:7.1f}  '
          f'area above 203 / 600 / 990 nits  {100*stats["above_203"]:7.3f} %  '
          f'{100*stats["above_600"]:7.3f} %  {100*stats["above_990"]:7.3f} %')
    if args.movie:
        film=from_film(args.movie,n-args.first)
        out['encoded']=scope(film)
        out.update(compare(src,film))
        info+=f'  abs(PQ) mean {out["mean_abs_PQ_10bit"]:.2f}  P99 {out["p99_abs_PQ_10bit"]:.2f}'
    print(info,flush=True)
    return out


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('frames',type=Path)
    parser.add_argument('samples',nargs='+',type=int)
    parser.add_argument('--movie',type=Path)
    parser.add_argument('--first',type=int,default=0,help='Frame index of first sample in the movie')
    parser.add_argument('--json',type=Path)
    a=parser.parse_args()
    if any(n<a.first for n in a.samples):parser.error('Frame precedes start of film')
    rows=[measure(n,a) for n in a.samples]
    if a.json:a.json.write_text(json.dumps(rows,indent=2,allow_nan=False)+'\n')

