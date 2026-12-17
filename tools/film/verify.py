#!/usr/bin/env python3
"""Check film deliveries independently, including actual media decode.

python3 tools/film/verify.py /scratch/master Apollo-11.mp4 --compare

The full decode checks the time and size of every frame and audio packet.
The optional comparison reads every selected PNG again, downsamples with
the delivery scaler, then measures SSIM and PSNR including chroma. With
--profile hdr it decodes and compares against the separate PQ frames.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
from struct import unpack_from
import subprocess
import tempfile
from encode import FPS, PROGRAM, write_metadata, video
from tracks import movie,handler


def verify_container(path,n,edit,first,tracks,chapters,profile):
    mov=profile=='prores'
    single=profile in ('web','web1080','prores')
    h={'master':2160,'hd':1080,'web':720,'web1080':1080,'prores':2160,'hdr':2160}[profile]
    w=h*16//9
    with path.open('rb') as f:
        _,moov,b=movie(f)
    def u32(p):return unpack_from('>I',b,p)[0]
    def times(box):
        i=box.data
        return unpack_from('>IQ' if b[i] else '>II',b,i+(20 if b[i] else 12))
    scale,length=times(moov.child(b,b'mvhd'))
    assert abs(length-scale*n/FPS)<1.001,(scale,length,n/FPS)
    rows=list(moov.children(b,b'trak'))
    kinds=[handler(t,b) for t in rows]
    expected=[b'vide',b'soun'] if single else [b'vide',b'soun',b'soun']+[b'sbtl']*len(tracks)+[b'text']
    assert kinds==expected,(kinds,expected)
    starts={0}|{s['start']-first for s in edit if first<s['start']<first+n}
    for i,(t,k) in enumerate(zip(rows,kinds)):
        tk=t.child(b,b'tkhd').data
        enabled=b[tk+3]&1
        assert enabled==(i<2),(i,enabled)
        media=t.child(b,b'mdia')
        rate,duration=times(media.child(b,b'mdhd'))
        table=media.child(b,b'minf').child(b,b'stbl')
        count=u32(table.child(b,b'stsz').data+8)
        fmt=table.child(b,b'stsd').data+8
        if k==b'vide':
            assert (count,rate,duration)==(n,24000,n*1000)
            assert unpack_from('>HH',b,fmt+32)==(w,h)
            assert b[fmt+4:fmt+8]==(b'ap4h' if mov else b'hvc1' if profile=='hdr' else b'avc1')
            colr=b.find(b'colr',fmt+86,fmt+u32(fmt))
            tag=(9,16,9) if profile=='hdr' else (1,1,1)
            assert colr>0 and unpack_from('>HHH',b,colr+8)==tag,'Wrong color tags'
            sync=list(table.children(b,b'stss'))
            if sync:
                d=sync[0].data
                keys={u32(d+8+4*j)-1 for j in range(u32(d+4))}
                assert starts<=keys,('Missing key frames at cuts',starts-keys)
        elif k==b'soun':
            assert rate==48000 and unpack_from('>H',b,fmt+24)[0]==2
            if mov:assert b[fmt+4:fmt+8]==b'in24' and count==n*2000
            edits=t.child(b,b'edts').child(b,b'elst').data
            assert not b[edits] and u32(edits+4)==1
            trim=u32(edits+12)
            assert duration-trim==n*2000,(duration,trim,n*2000)
        elif k==b'text':
            assert count==len(chapters)
        if k in (b'soun',b'sbtl') and not single and not mov:
            names=t.child(b,b'udta')
            display=names.child(b,b'tnam')
            normal=names.child(b,b'name')
            label=b[normal.data:normal.end].decode('utf8')
            assert b[display.data+6:display.end]==label.encode('utf8')+b'\0'
            expected_label=(['Flight audio and NASA radio','Exterior sound only']+[x[1] for x in tracks])[i-1]
            assert label==expected_label
    if not single and not mov:
        chpl=moov.child(b,b'udta').child(b,b'chpl')
        p=chpl.data+8
        assert b[p]==len(chapters)
        p+=1
        for frame,title in chapters:
            time,size=unpack_from('>QB',b,p)
            assert abs(time/1e7-frame/FPS)<.001
            assert b[p+9:p+9+size].decode('utf8')==title
            p+=9+size
        assert p==chpl.end
    return {'width':w,'height':h,'duration':length/scale,'chapters':len(chapters),'keyed_cuts':len(starts)}


def ff(*args):
    return subprocess.check_output([PROGRAM,'-nostdin','-hide_banner','-v','error','-xerror',*map(str,args)],
                                   encoding='utf8')


def verify_decode(path,n,tracks,profile,info):
    single=profile in ('web','web1080','prores')
    for j,(srt,title) in enumerate(tracks):
        text=ff('-i',path,'-map',f'0:s:{j}','-f','srt','-')
        assert text.strip()==srt.read_text().strip(),f'Caption mismatch, {title}'
    info['subtitle_cues']=[s.read_text().count(' --> ') for s,label in tracks]
    count=2 if single else 3
    duration=[0]*count
    hashes=[hashlib.sha256() for _ in range(count)]
    lines=ff('-threads','4','-i',path,'-map','0:v:0','-map','0:a','-fps_mode','passthrough',
             '-c:a','pcm_f32le','-threads','2','-f','framehash','-hash','sha256','-')
    assert '#tb 0: 1/24\n' in lines
    bytes_video=info['width']*info['height']*(6 if profile=='prores' else 3 if profile=='hdr' else 1.5)
    for s in range(1,count):
        assert f'#tb {s}: 1/48000\n' in lines and f'#channel_layout_name {s}: stereo\n' in lines
    for line in lines.splitlines():
        if line.startswith('#'):continue
        cols=line.split(',')
        index,dts,pts,dt,size=map(int,cols[:5])
        assert dts==pts==duration[index],('Gap in stream',index,dts,pts,duration[index])
        if not index:assert dt==1 and size==bytes_video
        else:assert dt>0 and size==dt*8
        duration[index]+=dt
        hashes[index].update(bytes.fromhex(cols[5]))
    assert duration[0]==n
    for d in duration[1:]:
        # AAC is decoded in whole 1024-sample blocks. Both full-length
        # editions end exactly on a block. Short tests may require trim.
        assert n*2000<=d<n*2000+1024
        if n*2000%1024==0:assert d==n*2000
    info.update(decoded_frames=duration[0],audio_samples=duration[1:],
                stream_digests=[h.hexdigest() for h in hashes])


def compare(path,frames,first,n,profile,info):
    if profile=='hdr':
        from hdr import delivery
        scale=delivery.SCALE
    else:
        args=video(profile,None,2,None,None,None)
        scale=args[args.index('-vf')+1]
    filters=(f'[1:v]{scale},settb=1/24,setpts=N,split[ref][ref2];'
             '[0:v]settb=1/24,setpts=N,split[pic][pic2];'
             '[pic][ref]ssim=stats_file=-:shortest=1[s];'
             '[pic2][ref2]psnr=stats_file=-:shortest=1[p]')
    start=['-filter_complex_threads','3','-threads','3','-i',path]
    end=['-filter_complex',filters,'-map','[s]','-map','[p]','-f','null','-']
    if profile=='hdr':
        cmd=[PROGRAM,'-nostdin','-hide_banner','-v','error','-xerror',*start,*delivery.raw_input(),*end]
        lines=delivery.pipe(frames,first,first+n,cmd,capture=True)
    else:
        lines=ff(*start,'-threads','3','-framerate',24,'-start_number',first,'-i',frames/'%05d.png',*end)
    for name,key in [('ssim','All:'),('psnr','psnr_avg:')]:
        data=[float(t) for t in re.findall(r'\b'+key+r'([\d.]+|inf)',lines)]
        assert len(data)==n,(len(data),n)
        info[name]={'mean':round(sum(data)/n,6),'minimum':min(data),'worst_frame':first+data.index(min(data))}


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('frames',type=Path)
    p.add_argument('movie',type=Path)
    p.add_argument('--profile',default='master',choices=['master','hd','web','web1080','prores','hdr'])
    p.add_argument('--first',type=int,default=0)
    p.add_argument('--last',type=int)
    p.add_argument('--compare',action='store_true')
    p.add_argument('--json',type=Path)
    a=p.parse_args()
    path=a.movie
    edit=json.loads((a.frames/'film.json').read_text())['edit']
    last=a.last or edit[-1]['end']
    n=last-a.first
    with tempfile.TemporaryDirectory() as tmp:
        meta,tracks=write_metadata(edit,a.first,last,Path(tmp))
        chapters=[(int(t),label) for t,label in re.findall('START=(\\d+)\nEND=\\d+\ntitle=(.*)',meta.read_text())]
        if a.profile in ('web','web1080','prores'):chapters,tracks=[],[]
        info=verify_container(path,n,edit,a.first,tracks,chapters,a.profile)
        if a.profile=='hdr':
            from hdr import delivery
            delivery.metadata(PROGRAM,a.frames,a.first,n,path,info)
        print('Verified container',info,flush=True)
        verify_decode(path,n,tracks,a.profile,info)
        print('Verified decode',info['decoded_frames'],info['audio_samples'],flush=True)
        if a.compare:compare(path,a.frames,a.first,n,a.profile,info)
    with path.open('rb') as f:
        digest=hashlib.sha256()
        for block in iter(lambda:f.read(1024*1024),b''):
            digest.update(block)
        info.update(file=path.name,bytes=path.stat().st_size,sha256=digest.hexdigest())
    result=json.dumps(info,ensure_ascii=False,indent=2)
    if a.json:a.json.write_text(result+'\n')
    print(result)

if __name__=='__main__':main()
