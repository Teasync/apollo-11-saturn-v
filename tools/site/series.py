"""Losslessly partition compressed time series on existing record boundaries."""
import gzip
import hashlib
import struct
import subprocess
from pathlib import Path

# Bound the decoded working set at ignition. The relatively large ignition
# blocks let a phone fetch most of the short transient during the countdown.
SERIES={'cryogenic':1_800_000,'lightoff':4_300_000,'deluge':3_000_000}


def encoded_block(root,chunk):
    digest=hashlib.sha256(chunk).hexdigest()
    name=root/(digest+'.gz')
    if not name.exists():
        temp=root/(digest+'.partial')
        temp.write_bytes(gzip.compress(chunk,compresslevel=9,mtime=0))
        temp.replace(name)
    if gzip.decompress(name.read_bytes())!=chunk:raise ValueError(f'Corrupt compressed block {digest}')
    return name


def partition(path,kind,cache):
    limit=SERIES[kind]
    root=Path(cache)/'series'
    root.mkdir(parents=True,exist_ok=True)
    if kind=='lightoff':
        # Keep every step of the 32 Hz solver. Only its view-independent
        # lighting moves from the phone to the packaging step.
        script=Path(__file__).with_name('ignition.cjs')
        engine=script.resolve().parents[2]/'engine.wasm'
        key=hashlib.sha256(script.read_bytes()+engine.read_bytes()+path.read_bytes()).hexdigest()
        output=root/(key+'.lit')
        if not output.exists():
            raw=subprocess.check_output(['node',script,path,engine])
            temp=root/(key+'.partial')
            temp.write_bytes(raw)
            temp.replace(output)
        raw=output.read_bytes()
    else:
        raw=gzip.decompress(path.read_bytes())
    head=struct.Struct('<fI')
    cursor=0
    previous=float('-inf')
    number=0
    proof=hashlib.sha256()
    while cursor<len(raw):
        start=cursor
        times=[]
        while cursor<len(raw):
            time,size=head.unpack_from(raw,cursor)
            end=cursor+head.size+size
            if times and end-start>limit:break
            # Vent frames become empty after the supply is disconnected.
            if time<=previous or (size==0 and kind!='cryogenic') or end>len(raw):raise ValueError(f'Bad {kind} key at {cursor}')
            times.append(time)
            previous=time
            cursor=end
        chunk=raw[start:cursor]
        name=encoded_block(root,chunk)
        proof.update(chunk)
        yield f'{kind}-{number:02}',name,dict(series=kind,keys=times)
        number+=1
    if proof.digest()!=hashlib.sha256(raw).digest():raise ValueError('Incomplete '+kind)


def weather(path,cache):
    """Separate the original ERA5 planes without changing quantization."""
    root=Path(cache)/'series'
    root.mkdir(parents=True,exist_ok=True)
    raw=gzip.decompress(path.read_bytes())
    cursor=0
    sky=1440*721*4*2
    wind=720*361*4
    sizes=[('sky14',sky),('sky16',sky),('sky18',sky),('wind14',wind),('wind16',wind)]
    assert sum(n for _,n in sizes)==len(raw)
    for key,size in sizes:
        chunk=raw[cursor:cursor+size]
        cursor+=size
        name=encoded_block(root,chunk)
        yield key,name


def fixed_asset(path,cache):
    """Gzip native bytecode or a reversible four-plane texture prediction."""
    root=Path(cache)/'fixed'
    root.mkdir(parents=True,exist_ok=True)
    raw=path.read_bytes()
    code='gzip'
    if path.suffix=='.vol':
        # The original voxels are interleaved RGBA8. Transpose, difference
        # modulo 256 along each plane, then compress without quantization.
        if len(raw)%4:raise ValueError('Not an RGBA8 field')
        data=bytearray()
        for channel in range(4):
            plane=raw[channel::4]
            data.append(plane[0])
            data.extend((a-b)&255 for a,b in zip(plane[1:],plane))
        code='rgba-delta'
        raw=bytes(data)
    return encoded_block(root,raw),{'packing':code,'unpacked':len(raw)}

