"""PQ plate integrity, BT.2100 conversion, HDR10 light levels and real decode checks."""
import json
import math
import os
from pathlib import Path
import re
import subprocess

PLATES=os.environ.get('PLATES','plates')
WIDTH,HEIGHT,FPS=3840,2160,24
# D65, BT.2020 container, 1,000 cd/m² target. The simulated print uses
# BT.709 primaries and is transformed in linear light before PQ.
DISPLAY='G(8500,39850)B(6550,2300)R(35400,14600)WP(15635,16450)L(10000000,50)'
SCALE=('zscale=matrixin=gbr:rangein=full:primariesin=2020:transferin=smpte2084:'
       'matrix=2020_ncl:range=limited:primaries=2020:transfer=smpte2084:chromal=left:'
       'filter=spline36:dither=ordered,format=yuv420p10le,'
       'setparams=range=tv:colorspace=bt2020nc:color_primaries=bt2020:color_trc=smpte2084')

def raw_input():
    return ['-f','rawvideo','-pixel_format','gbrp16le','-video_size',f'{WIDTH}x{HEIGHT}',
            '-framerate',str(FPS),'-i','pipe:0']

def levels(folder,first,last):
    high,average=0,0
    for i in range(first,last):
        row=json.loads((folder/f'{i:05}.json').read_text())
        assert i==row['n'] and 0<=row['average']<=row['fall']+.0001 and row['fall']<=row['peak']+.0001
        assert 0<row['peak']<=1000.0001
        high=max(high,row['peak']);average=max(average,row['fall'])
    return math.ceil(high-1e-6),math.ceil(average-1e-6)

def settings(a,first,last):
    cll,fall=levels(a.frames,first,last)
    print(f'Measured MaxCLL {cll} cd/m², MaxFALL {fall} cd/m²',flush=True)
    limit=a.rate or 126
    options=':'.join(['colorprim=bt2020','transfer=smpte2084','colormatrix=bt2020nc',
        'range=limited','chromaloc=0','hdr10=1','hdr10-opt=1','open-gop=0','high-tier=1',
        'master-display='+DISPLAY,f'max-cll={cll},{fall}','level-idc='+(a.level or '5.1'),
        'pools='+str(a.threads),'frame-threads='+str(max(1,min(4,a.threads//2))),
        'no-info=1','log-level=warning'])
    return ['-filter_threads','2','-vf',SCALE,'-pix_fmt','yuv420p10le',
            '-color_primaries','bt2020','-color_trc','smpte2084','-colorspace','bt2020nc',
            '-color_range','tv','-chroma_sample_location','left',
            '-c:v','libx265','-tag:v','hvc1','-profile:v','main10',
            '-preset',a.preset or 'slow','-tune','grain',
            '-crf',str(a.crf if a.crf is not None else 14),'-maxrate',str(limit)+'M',
            '-bufsize',str(min(160,int(1.5*limit)))+'M','-g','48','-keyint_min','1','-forced-idr','1',
            # x265 repeats parameter sets for HDR. hvc1 carries them in
            # hvcC. Retain all mastering/light-level SEI in the samples.
            '-x265-params',options,'-bsf:v','filter_units=remove_types=32|33|34']

def pipe(folder,first,last,command,capture=False):
    # The C++ decoder verifies every CRC before emitting a full frame.
    args=[PLATES,'stream',str(WIDTH),str(HEIGHT),str(folder),str(first),str(last)]
    with subprocess.Popen(args,stdout=subprocess.PIPE) as source:
        try:
            result=subprocess.run(list(map(str,command)),stdin=source.stdout,check=True,
                                  stdout=subprocess.PIPE if capture else None)
        finally:
            source.stdout.close()
        if source.wait():raise RuntimeError('PQ input failed')
        if capture:return result.stdout.decode('utf8')

def metadata(program,folder,first,n,path,info):
    # Require the HEVC stream itself to report the signaled values, in
    # addition to checking the hvc1 and nclx boxes in the container.
    raw=subprocess.run([program,'-hide_banner','-nostdin','-threads','2','-i',str(path),
                        '-map','0:v:0','-vf','showinfo','-an','-frames:v','1','-f','null','-'],
                       stdout=subprocess.DEVNULL,stderr=subprocess.PIPE,check=True).stderr.decode()
    cll,fall=levels(folder,first,first+n)
    assert 'Main 10' in raw and 'yuv420p10le' in raw
    for key in ['color_space:bt2020nc','color_primaries:bt2020','color_trc:smpte2084','color_range:tv']:
        if key not in raw:raise ValueError(key+' missing from decoded picture')
    if not re.search(r'MaxCLL\s*=\s*'+str(cll)+r'\D+MaxFALL\s*=\s*'+str(fall)+r'\b',raw,re.I):
        raise ValueError('Missing measured light levels in HEVC stream\n'+raw[-1850:])
    if not re.search(r'mastering display',raw,re.I):raise ValueError('Missing mastering display SEI')
    for level in ['has_primaries:1','has_luminance:1','max_luminance=1000.','min_luminance=0.005']:
        if level not in raw:raise ValueError('Wrong virtual mastering display '+level)
    trace=subprocess.run([program,'-hide_banner','-nostdin','-i',str(path),'-map','0:v:0',
                          '-frames:v','1','-c:v','copy','-bsf:v','trace_headers','-f','null','-'],
                         stdout=subprocess.DEVNULL,stderr=subprocess.PIPE,check=True).stderr.decode()
    extradata,picture=trace.split('Packet:',1)
    for key in ['Video Parameter Set','Sequence Parameter Set','Picture Parameter Set']:
        assert key in extradata and key not in picture,'hvc1 parameter set placement'
    assert 'Mastering Display Colour Volume' in picture
    info['hdr']={'color':'BT.2020 PQ','bits':10,'maxCLL':cll,'maxFALL':fall}
