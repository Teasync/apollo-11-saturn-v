"""Prepare a sky in the launch site's east/up/south inertial frame.
Input files are cached in a directory passed as the only argument.
Regeneration needs Python 3, numpy and public JPL and HEASARC data.
"""
from datetime import datetime
import csv, gzip, math, sys, urllib.parse, urllib.request
from pathlib import Path
import numpy as np

cache=Path(sys.argv[1])
cache.mkdir(exist_ok=True,parents=True)
out=Path(__file__).resolve().parent.parent/'engine'
def get(url,name):
    f=cache/name
    if not f.is_file():
        with urllib.request.urlopen(url,timeout=180) as r:
            data=r.read()
        f.write_bytes(data)
    return f

def ephemeris(ident):
    query=dict(COMMAND=str(ident), OBJ_DATA='NO', MAKE_EPHEM='YES', EPHEM_TYPE='OBSERVER',
        CENTER='coord@399', COORD_TYPE='GEODETIC', SITE_COORD='-80.6043,28.6084,0.024',
        START_TIME='1969-07-16 13:31', STOP_TIME='1969-07-16 18:00', STEP_SIZE='10 m',
        QUANTITIES='1,2,4,7,9,10,13,14,15,17,20,23',
        CSV_FORMAT='YES',RANGE_UNITS='KM',ANG_FORMAT='DEG',EXTRA_PREC='YES')
    url='https://ssd.jpl.nasa.gov/api/horizons.api?format=text&'+'&'.join(
        k+'=%27'+urllib.parse.quote(v)+'%27' for k,v in query.items())
    data=get(url,f'jpl-{ident}.txt').read_text().split('$$SOE')[1].split('$$EOE')[0]
    rows=list(csv.reader(data.strip().splitlines()))
    assert len(rows)==27 and rows[-1][0].strip().endswith('17:51')
    return rows

rad=math.pi/180.
lat=28.6084*rad
omega=7.292115e-5
pole=np.array([0,np.sin(lat),-np.cos(lat)])
site=np.array([0.,6371.0245,0.])
def norm(v):
    return v/np.linalg.norm(v)
def rotate(v,n,a):
    return v*np.cos(a)+np.cross(n,v)*np.sin(a)+n*np.dot(n,v)*(1-np.cos(a))
def topo(r):
    az,el=np.deg2rad([float(r[7]),float(r[8])])
    return np.array([np.cos(el)*np.sin(az),np.sin(el),-np.cos(el)*np.cos(az)])
def vec(v):
    return '{'+','.join(f'{a:.12g}' for a in v)+'}'
sol,luna=ephemeris(10),ephemeris(301)
with open(out/'ephemeris.inc','w') as f:
    print('// tools/ephemeris.py · JPL Horizons · t = −60 s + 600 s × row',file=f)
    for i,(s,m) in enumerate(zip(sol,luna)):
        seconds=i*600-60
        def eci(v):return rotate(v,pole,omega*seconds)
        d=topo(m)
        solar=norm(site+float(s[20])*topo(s))
        p=site+float(m[20])*d
        # Selenographic pole position angle, measured eastward from north.
        lng,dec,pa=np.deg2rad([float(m[j]) for j in [14,15,18]])
        east=norm(np.cross(pole,d))
        north=np.cross(d,east)
        axis=(north*np.cos(pa)+east*np.sin(pa))*np.cos(dec)-d*np.sin(dec)
        zero=rotate(norm(-d-np.sin(dec)*axis),axis,-lng)
        sanity=np.deg2rad([float(m[k]) for k in (16,17)])
        subsolar=rotate(zero,axis,sanity[0])*np.cos(sanity[1])+axis*np.sin(sanity[1])
        assert np.linalg.norm(norm(solar*float(s[20])-p)-subsolar)<.0005
        print('{'+','.join(vec(eci(x)) for x in (solar,p,axis,zero))+'},',file=f)
print('Sun',topo(sol[0]),'Moon',topo(luna[0]),'Moon illumination',luna[0][12])

# FK5 J2000 -> 16 July 1969. Apply proper motion and IAU 1976 precession
# (equations 3.2-10 through 3.2-12 of the NASA GEONS reference).
epoch=datetime(1969,7,16,13,32)
t=(epoch-datetime(2000,1,1,12)).total_seconds()/(36525*86400)
asc=rad/3600.
zeta=(2306.2181*t+.30188*t*t+.017998*t**3)*asc
theta=(2004.3109*t-.42665*t*t-.041833*t**3)*asc
z=(2306.2181*t+1.09468*t*t+.018203*t**3)*asc
sid=float(sol[0][9])*15*rad+omega*60.
def launch(ra,dec):
    a=ra+zeta
    x=math.cos(dec)*math.cos(a)*math.cos(theta)-math.sin(dec)*math.sin(theta)
    y=math.cos(dec)*math.sin(a)
    p=math.sin(dec)*math.cos(theta)+math.cos(dec)*math.cos(a)*math.sin(theta)
    r=math.atan2(y,x)+z-sid
    c=math.hypot(x,y)
    return [math.sin(r)*c,c*math.cos(r)*math.cos(lat)+p*math.sin(lat),
            c*math.cos(r)*math.sin(lat)-p*math.cos(lat)]
cat=get('https://heasarc.gsfc.nasa.gov/FTP/heasarc/dbase/tdat_files/heasarc_bsc5p.tdat.gz','yale5.gz')
cols=[]
stars=[]
with gzip.open(cat,'rt',encoding='latin1') as source:
    for line in source:
        if line.startswith('line[1]'):cols=line.split('=')[1].split()
        if line.startswith('<DATA>'):break
    for line in source:
        if line.startswith('<END>'):break
        r=dict(zip(cols,line.split('|')))
        if not r.get('vmag') or not r.get('ra') or not r.get('dec'):continue
        dec=float(r['dec'])*rad
        ra=float(r['ra'])*rad+float(r['pmra'] or 0.)*asc*t*100./math.cos(dec)
        dec+=float(r['pmdec'] or 0.)*asc*t*100.
        mag=float(r['vmag'])
        bv=float(r['bv_color'] or .38)
        point=[round(k*32767.) for k in launch(ra,dec)]
        point+=[min(255,round((mag+2.)*24.)), min(255,max(0,round((bv+.5)*96)))]
        stars.append((mag,point))
assert len(stars)>8800 and min(stars)[0]<-1.3
with open(out/'stars.inc','w') as f:
    print('// tools/ephemeris.py · positions, V and B−V from Yale BSC5 via HEASARC',file=f)
    for mag,p in sorted(stars):
        print('{'+','.join(map(str,p))+'},',file=f)
print(len(stars),'stars. Brightest',min(stars))
