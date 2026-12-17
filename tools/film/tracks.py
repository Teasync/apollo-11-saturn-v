"""QuickTime track names and default selection for the film exports."""
from dataclasses import dataclass
from struct import pack, unpack, unpack_from


@dataclass(frozen=True)
class Box:
    kind: bytes
    start: int
    data: int
    end: int

    def children(self, buf, kind=None):
        p=self.data
        while self.end-p>=8:
            n,name=unpack_from('>I4s',buf,p)
            head=8
            if n==1:
                n=unpack_from('>Q',buf,p+8)[0]
                head=16
            elif n==0:
                n=self.end-p
            if not head<=n<=self.end-p:
                raise ValueError(f'Invalid box size for {name!r} at {p}')
            if kind is None or name==kind:
                yield Box(name,p,p+head,p+n)
            p+=n
        if p!=self.end:
            raise ValueError(f'Incomplete {self.kind!r} at {p}')

    def child(self, buf, name):
        result,=self.children(buf,name)
        return result


def movie(f):
    """Read just the fast-start header even when the media exceeds 4 GB."""
    while True:
        offset=f.tell()
        n,name=unpack('>I4s',f.read(8))
        if n==1:n=unpack('>Q',f.read(8))[0]
        if n<f.tell()-offset or name==b'mdat':
            raise ValueError('Expected a fast-start movie')
        if name==b'moov':
            size=offset+n-f.tell()
            if not 8<size<=64*1024*1024:
                raise ValueError('Implausible movie header size')
            location=f.tell()
            buf=bytearray(f.read(size))
            if len(buf)!=size:raise ValueError('Incomplete movie header')
            return location,Box(name,0,0,size),buf
        f.seek(offset+n)


def handler(trak,buf):
    pos=trak.child(buf,b'mdia').child(buf,b'hdlr').data
    return bytes(buf[pos+8:pos+12])


def reserved_title(label):
    # Reserve the exact byte count for tnam in FFmpeg's existing title.
    return label+'_'*(15+len(label.encode('utf8')))


def label_tracks(path,labels):
    """Keep name and handler_name for VLC/FFmpeg, add tnam for Apple.

    Replace only the temporary reserved title. Keep every parent size and
    data offset identical, including in movies using 64-bit chunk offsets.
    Subtitle samples and optional selection remain available even though
    neither subtitle track is enabled on open.
    """
    with path.open('r+b') as f:
        p,moov,buf=movie(f)
        written=[]
        for trak in moov.children(buf,b'trak'):
            kind=handler(trak,buf)
            if kind not in (b'soun',b'sbtl'):continue
            label=labels[len(written)]
            name=trak.child(buf,b'udta').child(buf,b'name')
            if buf[name.data:name.end]!=reserved_title(label).encode('utf8'):
                raise ValueError(f'Missing label reservation for {label}')
            text=label.encode('utf8')
            standard=pack('>I4s',8+len(text),b'name')+text
            # Full box v0, no flags, ISO-639 packed "eng", C string.
            localized=pack('>I4sIH',15+len(text),b'tnam',0,0x15c7)+text+b'\0'
            if name.end-name.start!=len(standard)+len(localized):
                raise ValueError('Reserved title has unexpected length')
            buf[name.start:name.end]=standard+localized
            if kind==b'sbtl':
                tkhd=trak.child(buf,b'tkhd')
                buf[tkhd.data+3]&=0xfe
            written.append(label)
        if written!=labels:raise ValueError(f'Found unexpected tracks {written}')
        f.seek(p)
        f.write(buf)
