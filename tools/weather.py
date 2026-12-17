#!/usr/bin/env python3
"""Integrate pressure-level reanalysis for the 3D cloud renderer.

Requires numpy and numcodecs. Cache directory contains the unmodified Zarr
chunks from Google ARCO-ERA5. Pass --fetch once to populate missing chunks.
The resulting volume is distributed with the player, see assets/README.md.
"""
import argparse, datetime, gzip, json, os
from pathlib import Path
from urllib.request import urlopen
import numpy as np
from numcodecs import blosc

URL = 'https://storage.googleapis.com/gcp-public-data-arco-era5/ar/full_37-1h-0p25deg-chunk-1.zarr-v3/'
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('folder', type=Path)
parser.add_argument('--output', default='assets/clouds.gz', type=Path)
parser.add_argument('--fetch', action='store_true')
args = parser.parse_args()
args.folder.mkdir(parents=True, exist_ok=True)


def raw(s):
    name = 'zmeta.json' if s == '.zmetadata' else 'era-' + s.replace('/', '-')
    p = args.folder / name
    if args.fetch and not p.exists():
        with urlopen(URL + s, timeout=120) as f:
            payload = f.read()
        p.write_bytes(payload)
    return p.read_bytes()


meta = json.loads(raw('.zmetadata'))['metadata']


def read(name, index=0):
    info = meta[name+'/.zarray']
    shape = info['chunks']
    x = raw(name + '/' + str(index) + ('.0' * (len(shape)-1)))
    data = np.frombuffer(blosc.decompress(x), dtype=info['dtype'])
    return data.reshape(shape).squeeze()


def index(hour):
    d = datetime.datetime(1969, 7, 16, hour) - datetime.datetime(1900, 1, 1)
    k = int(d.total_seconds()/3600)
    block, offset = divmod(k, meta['time/.zarray']['chunks'][0])
    assert read('time', block)[offset] == k
    return k


p = read('level').astype(np.float32)
assert np.allclose(read('latitude'), np.linspace(90., -90., 721))
assert np.allclose(read('longitude'), np.arange(1440)*.25)
assert np.all(np.diff(p) > 0)
# Standard tropospheric pressure altitude in kilometres. Clip the two
# bounding half-cells against the local surface pressure at each epoch.
z = 44.3308*(1 - (p/1013.25)**.190263)
perimeter = np.concatenate([[0.], .5*(p[1:]+p[:-1]), [1100.]])
shape = 721, 1440


def encode(cloud):
    return np.rint(255.*np.clip(cloud, 0, 1)).astype(np.uint8)


def clouds(hour):
    k = index(hour)
    surface = read('surface_pressure', k)/100
    liquid = read('specific_cloud_liquid_water_content', k)
    solid = read('specific_cloud_ice_water_content', k)
    f = read('fraction_of_cloud_cover', k)
    # tau = 3 Q_ext / (4 rho r_eff) * integral q dp/g
    # Local effective radii of 11 and 42 microns, extinction efficiency 2.
    # Retain both the mean optical thickness and fractional coverage.
    bands = [(0., 3.75), (3.75, 6.75), (6.75, 15.21)]
    depth, cover, center = [], [], []
    for lower, upper in bands:
        tau, fraction, first = [np.zeros(shape, np.float32) for _ in range(3)]
        for i, alt in enumerate(z):
            if not lower <= alt < upper:
                continue
            pressure = np.maximum(np.minimum(surface, float(perimeter[i+1]))
                                  - float(perimeter[i]), 0.)
            ext = (136.36*np.maximum(liquid[i], 0.)+38.95*np.maximum(solid[i], 0.))
            dt = ext*pressure*(100./9.80665)
            first += dt*alt
            tau += dt
            fraction = np.maximum(fraction, np.where(pressure > 0., f[i], 0.))
        centre = first/np.maximum(.002, tau)
        # Filter GRIB roundoff far from a cloud before quantisation.
        keep = np.clip((tau-.003)/.032, 0., 1.)
        fraction = np.where(fraction >= .007, fraction * keep, 0.)
        tau = np.where(fraction > 0., tau, 0.)
        depth.append(np.log1p(tau)*.1845)
        cover.append(fraction)
        center.append(centre*np.where(fraction > 0., 1., 0.)/upper)
        print(hour, lower, 'mean opacity, cover, height',
              *(round(float(x.mean()), 3) for x in (1-np.exp(-tau), fraction, centre[tau > .1])),
              'max depth', round(float(tau.max()),2))
    return [encode(np.stack(layer, axis=-1)) for layer in (
        [depth[0], cover[0], depth[1], cover[1]],
        [depth[2], cover[2], center[2], center[0]])]


def breeze(hour):
    # Midpoint of each interval, separately for low and high air. Extract
    # one vector per half degree. Bias zero into the middle of the byte.
    k = index(hour)
    out = np.empty((361, 720, 4), dtype=np.uint8)
    for i, name in enumerate(['u_component_of_wind', 'v_component_of_wind']):
        v = read(name, k)
        for j, (a, b) in enumerate([(725, 925), (225, 375)]):
            mean = np.mean(v[(p >= a) & (p <= b), ::2, ::2], axis=0)
            out[:, :, i+2*j] = np.rint(np.clip(mean*1.5+128., 0., 255.))
    return out


# Byte-plane separation improves the compression of thin cirrus and
# high-level humidity. The browser transposes on decode.
with args.output.open('wb') as dst, gzip.GzipFile(filename='', fileobj=dst, mode='wb',
                                                   compresslevel=7, mtime=0) as out:
    for hour in (14, 16, 18):
        for field in clouds(hour):
            out.write(field.transpose((2, 0, 1)).tobytes())
    for hour in (15, 17):
        field = breeze(hour)
        out.write(np.diff(field, axis=1, prepend=np.zeros_like(field[:, :1]))
                  .transpose((2, 0, 1)).tobytes())
print(args.output, args.output.stat().st_size)

