"""Make a segmented copy of the camera edit without recompressing it."""
from hashlib import sha256
from html import escape
import json
import os
from pathlib import Path
import re
import subprocess
from struct import unpack_from
import sys
from tempfile import TemporaryDirectory
TOOLS=Path(__file__).resolve().parent
sys.path.insert(0,str(TOOLS.parent/'film'))
from tracks import movie,handler,Box
from encode import FPS, PROGRAM, names, write_metadata


def dimensions(file):
    with file.open('rb') as f:
        _,moov,b=movie(f)
    tracks=list(moov.children(b,b'trak'))
    assert [handler(t,b) for t in tracks]==[b'vide',b'soun'],'Use a Web delivery with one audio track'
    sample=tracks[0].child(b,b'mdia').child(b,b'minf').child(b,b'stbl')
    box=sample.child(b,b'stsd')
    size=unpack_from('>HH',b,box.data+40)
    head=b.index(b'avcC',box.data,box.end)+5
    codec=b[head:head+3].hex().upper()
    n=unpack_from('>I',b,sample.child(b,b'stsz').data+8)[0]
    return size,n,codec


def ff(*flags,cwd=None):
    return subprocess.check_output([PROGRAM,'-hide_banner','-loglevel','error','-nostdin','-xerror',
                                    '-y',*map(str,flags)],cwd=cwd,text=True)


def packets(path):
    # Project the actual coded access units, ignoring container, duration
    # rounding at splice boundaries and AAC's one priming packet.
    stream=ff('-i',path,'-map','0:v','-map','0:a','-c','copy','-f','framehash','-')
    runs=[[],[]]
    for line in stream.splitlines():
        if line.startswith('#'):continue
        kind,dts,pts,ticks,size,h=map(str.strip,line.split(',')[:6])
        if kind=='1' and int(pts)<0:continue
        runs[int(kind)].append((int(pts),h))
    return runs


def segment(file,folder,count):
    """Make an independently seekable presentation of a single stream."""
    index='flight.m3u8'
    start='start.mp4'
    part='part-%03d.mp4'
    # Drop the AAC preroll access unit only. HLS players would otherwise
    # treat its negative PTS as the start of the movie, shifting every cut.
    # Preserve decode preroll for B frames, preventing an empty edit
    # before the first actual presentation when MSE reads the init segment.
    ff('-i',file,'-map','0:v','-map','0:a','-c','copy','-bsf:a',r'noise=drop=lt(pts\,0)',
       '-avoid_negative_ts','disabled','-f','hls','-hls_playlist_type','vod','-hls_segment_type','fmp4',
       '-hls_time','3','-hls_flags','independent_segments',
       '-hls_segment_filename',part,'-hls_fmp4_init_filename',start,index,cwd=folder)
    playlist=folder/index
    src=packets(file)
    assert len(src[0])==count and min(t for t,_ in src[0])==src[1][0][0]==0
    assert packets(playlist)==src,'Frame payloads or timestamps changed during segmentation'
    def resource(name):
        payload=(folder/name).read_bytes()
        return dict(url=name,bytes=len(payload),hash=sha256(payload).hexdigest())
    segments=[]
    end=0.
    for length,name in re.findall('#EXTINF:([0-9.]+),\n([^\\n]+)',playlist.read_text()):
        t=round(end*FPS)/FPS
        end+=float(length)
        segments.append(dict(**resource(name),start=t,stop=round(end*FPS)/FPS))
    assert abs(end-count/FPS)<.001
    init=resource(start)
    return dict(playlist=index,init=init,segments=segments,
                bytes=init['bytes']+sum(s['bytes'] for s in segments)),src


def resource(folder,name):
    payload=(folder/name).read_bytes()
    return dict(url=name,bytes=len(payload),hash=sha256(payload).hexdigest())


def audio_packets(path):
    rows=ff('-i',path,'-map','0:a','-c','copy','-f','framehash','-')
    result=[]
    for row in rows.splitlines():
        if row.startswith('#'):continue
        _,_,pts,_,_,checksum=row.split(',')[:6]
        if int(pts)>=0:result.append((int(pts),checksum.strip()))
    return result


def exterior_stream(wav,folder,work,count):
    # HLS and the JS players share the same exterior audio packets.
    # The default video stream retains its radio mix.
    audio=work/'exterior.m4a'
    ff('-i',wav,'-t',count/FPS,'-ar',48000,'-ac',2,'-c:a','aac','-b:a','192k',audio)
    ff('-i',audio,'-map','0:a','-c','copy','-bsf:a',r'noise=drop=lt(pts\,0)',
       '-avoid_negative_ts','disabled','-f','hls','-hls_playlist_type','vod','-hls_segment_type','fmp4',
       '-hls_time','3','-hls_segment_filename','mic-%03d.mp4','-hls_fmp4_init_filename','mic.mp4',
       'mic.m3u8',cwd=folder)
    path=folder/'mic.m3u8'
    audio_hashes=audio_packets(audio)
    assert audio_hashes==audio_packets(path)
    assert audio_hashes[0][0]==0 and 0<count*48000/FPS-audio_hashes[-1][0]<=1024
    files=['mic.m3u8','mic.mp4',*re.findall(r'^mic-\d+\.mp4$',path.read_text(),re.M)]
    return audio,audio_hashes,[resource(folder,name) for name in files]


def video_bytes(data):
    # FFmpeg writes a movie fragment containing a run of coded pictures,
    # then its audio packets. Require explicit offsets for both tracks.
    root=Box(b'root',0,0,len(data))
    moof=root.child(data,b'moof')
    mdat=root.child(data,b'mdat')
    begin=[]
    for index,track in enumerate(moof.children(data,b'traf')):
        tfhd=track.child(data,b'tfhd')
        flags,track_id=unpack_from('>II',data,tfhd.data)
        assert flags&0x020000 and track_id==index+1
        run=track.child(data,b'trun')
        assert data[run.data+3]&1
        begin.append(moof.start+unpack_from('>i',data,run.data+8)[0])
    assert len(begin)==2 and begin[0]==mdat.data<begin[1]<mdat.end
    return begin


def attach_exterior(file,folder,work,count,edition,src,audio,aac,codec,width,height):
    # Native HLS follows an explicitly selected external audio rendition.
    # The JS fallback uses the identical AAC by replacing just the MP4
    # headers and sound packets, without serving a second set of pictures.
    stem='ambient'
    variant=stem+'.m3u8'
    audio_rate=256000
    peak=max(8*s['bytes']/(s['stop']-s['start']) for s in edition['segments'])
    average=8*edition['bytes']*FPS/count
    (folder/variant).write_text(
        '#EXTM3U\n#EXT-X-VERSION:7\n#EXT-X-INDEPENDENT-SEGMENTS\n'
        '#EXT-X-MEDIA:TYPE=AUDIO,GROUP-ID="mic",NAME="Exterior only",LANGUAGE="zxx",'
        'DEFAULT=YES,AUTOSELECT=YES,CHANNELS="2",URI="mic.m3u8"\n'
        f'#EXT-X-STREAM-INF:BANDWIDTH={round(peak+audio_rate)},AVERAGE-BANDWIDTH={round(average+audio_rate)},'
        # Captions and shot labels are external WebVTT. Without this tag
        # WebKit can add a phantom in-band track and hide the selected one.
        f'RESOLUTION={width}x{height},FRAME-RATE={FPS:.3f},CODECS="avc1.{codec},mp4a.40.2",CLOSED-CAPTIONS=NONE,AUDIO="mic"\n'
        +edition['playlist']+'\n')
    alt=work/stem
    alt.mkdir()
    mux=alt/'listener.mp4'
    ff('-i',file,'-i',audio,'-map','0:v','-map','1:a','-c','copy','-movflags','+faststart',mux)
    other,changed=segment(mux,alt,count)
    assert changed[0]==src[0] and changed[1]==aac
    assert len(edition['segments'])==len(other['segments'])
    # Store a single small, content-checked file for browsers without HLS.
    packet=bytearray()
    for item in [edition['init'],*edition['segments']]:
        raw=(folder/item['url']).read_bytes()
        new=(alt/item['url']).read_bytes()
        if item is edition['init']:
            a=b=0
            x=y=len(new)
        else:
            a,b=video_bytes(raw)
            x,y=video_bytes(new)
            assert raw[a:b]==new[x:y]
        off=len(packet)
        packet+=new[:x]+new[y:]
        item['exterior']=[off,len(packet),x,a,b,sha256(new).hexdigest()]
    (folder/(stem+'.bin')).write_bytes(packet)
    edition['soundtrack']=dict(hls=resource(folder,variant),data=resource(folder,stem+'.bin'))
    print('Verified exterior mix with',len(aac),'audio packets,',len(packet),'fallback bytes')


def build_player(file,dest,tools,exterior=None):
    file=file.resolve()
    (width,height),count,codec=dimensions(file)
    assert count<=120*FPS
    duration=count/FPS
    digest=sha256(Path(__file__).read_bytes())
    for path in [file,exterior]:
        if path:
            with path.open('rb') as src:
                for block in iter(lambda:src.read(1024*1024),b''):digest.update(block)
    prefix='movie-'+digest.hexdigest()[:12]
    folder=dest/prefix
    folder.mkdir()
    high,src=segment(file,folder,count)
    if exterior:
        with TemporaryDirectory() as tmp:
            work=Path(tmp)
            audio,aac,high['microphones']=exterior_stream(exterior,folder,work,count)
            assert len(aac)==len(src[1]) and aac!=src[1]
            assert [t for t,_ in aac]==[t for t,_ in src[1]]
            extra=audio,aac,codec,width,height
            attach_exterior(file,folder,work,count,high,src,*extra)
    clock=subprocess.check_output(['node',tools/'shot-clock.cjs'],text=True)
    edit=json.loads(subprocess.check_output(['node','-e','process.stdout.write(JSON.stringify(require("./sequence.cjs").edit))'],
        cwd=tools.parent/'film',text=True))
    chapters=[]
    with TemporaryDirectory() as tmp:
        meta,subs=write_metadata(edit,0,count,Path(tmp))
        for s,title in re.findall(r'START=(\d+)\nEND=\d+\ntitle=(.*)',meta.read_text()):
            n=int(s)
            if n>=count:continue
            chapters.append({'time':n/FPS,'title':title})
        for path,_ in subs:
            text=re.sub(r'(\d{2}:\d{2}:\d{2}),(\d{3})',r'\1.\2',path.read_text())
            (folder/(path.stem+'.vtt')).write_text('WEBVTT\n\n'+text)
    for i,chapter in enumerate(chapters):
        begin=chapter['time']
        end=chapters[i+1]['time'] if i<len(chapters)-1 else duration
        preview=begin+min((end-begin)*.46,2.14)
        chapter['still']=f'cut-{i:02d}.jpg'
        ff('-ss',preview,'-i',file,'-frames:v','1','-vf','scale=320:180:flags=lanczos',
            '-q:v','2',folder/chapter['still'])
    info={'base':prefix+'/','codec':f'video/mp4; codecs="avc1.{codec}, mp4a.40.2"',
          'width':width,'height':height,'frames':count,'fps':FPS,'duration':duration,
          **high,'chapters':chapters,'titles':[names.get(s['name'],s['name']) for s in edit]}
    script=(tools/'film.js').read_text().replace('/*STREAM*/',json.dumps(info)).replace('/*CLOCK*/',clock)
    script=script.replace('/*TRANSFER*/',(tools/'transfer.js').read_text())
    (dest/'film.js').write_text(script)
    subprocess.run(['node','--check',dest/'film.js'],check=True)
    (dest/'film.css').write_text((tools/'film.css').read_text())
    label='Watch film' if count==FPS*120 else 'Preview'
    stamp=f'{int(duration)//60}:{int(duration)%60:02}'
    print('Validated',len(high['segments']),'independent fragments,',count,'pictures,',len(src[1]),'audio packets,',len(chapters),'chapters')
    return f'''<button class="action" type="button" id="playFilm" aria-haspopup="dialog">
                <svg viewBox="0 0 24 24" fill="currentColor" aria-hidden="true">
                    <path d="M6.2 4.3a1.2 1.2 0 0 1 1.8-1l13 7.7a1.2 1.2 0 0 1 0 2L8 20.7a1.2 1.2 0 0 1-1.8-1Z"/>
                </svg>
                {escape(label)} <span class="duration">{stamp}</span>
            </button>'''

