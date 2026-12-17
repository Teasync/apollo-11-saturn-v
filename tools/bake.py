#!/usr/bin/env python3
"""Rebuild one or more native simulation fields into a separate directory.

Example: python3 tools/bake.py --out /tmp/fields atmosphere eddies
The player already contains these data. This step is for changing the solvers.
"""
import argparse
import gzip
import hashlib
import os
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
FAST = ('-ffast-math',)
# target: source, additional compiler flags, asset name, extra solver arguments
SINGLE = {
    'atmosphere': ('atmosphere', (), 'atmosphere.vol', ()),
    'eddies': ('flow/eddy', FAST, 'eddies.vol', ()),
    'insulation': ('insulation', ('-ffp-contract=fast',), 'insulation.vol', (2100,)),
    'stream': ('flow/jet', ('-ffp-contract=fast', '-fno-math-errno'), 'stream.gz', ()),
    'shear': ('flow/shear', FAST, 'shear.gz', ()),
    'shroud': ('flow/shroud', FAST, 'shroud.gz', ()),
    'vents': ('flow/vent', FAST, 'vents.gz', (-60,)),
    'start': ('flow/start', (), 'start.gz', ()),
}
PAD = {'pad': ('pad.gz', ()), 'cinema': ('cinema/pad.gz', ('-DFULL_PAD',))}
TARGETS = [*SINGLE, 'sonic', *PAD]


def digest(file):
    h = hashlib.sha256()
    with (gzip.open if file.suffix == '.gz' else open)(file, 'rb') as source:
        for block in iter(lambda: source.read(1048576), b''):
            h.update(block)
    return h.hexdigest()


def compile_tool(work, source, flags):
    program = work / (Path(source).stem + ('-full' if '-DFULL_PAD' in flags else ''))
    subprocess.run([os.environ.get('CXX', 'clang++'), '-std=c++20', '-O3', '-march=native',
                    *flags, ROOT / 'tools' / (source + '.cpp'), '-o', program], check=True)
    return program


def verify_pad(directory):
    # Full solver writes 14 states/s from T-6.5 through T+19 inclusive.
    for index in range(358):
        path = directory / f'{index:04d}.vol'
        with path.open('rb') as file:
            nx, ny, nz, dx, t = struct.unpack('<iiiff', file.read(20))
        if (nx, ny, nz) != (320, 180, 488) or not dx > 0 or abs(t - (index - 91) / 14) > .0001:
            raise ValueError(f'Wrong grid or timestamp in {path}')


def write_asset(raw, name, options):
    dst = options.out / name
    dst.parent.mkdir(parents=True, exist_ok=True)
    # Use a staging file on the destination filesystem so that interruption
    # cannot leave an incomplete player field with a legitimate final name.
    with tempfile.TemporaryDirectory(dir=dst.parent) as tmp:
        staged = Path(tmp) / dst.name
        if name.endswith('.gz'):
            with staged.open('wb') as stream:
                subprocess.run(['gzip', '-9', '-n', '-c', raw], stdout=stream, check=True)
        else:
            shutil.copyfile(raw, staged)
        result = digest(staged)
        if options.compare and result != digest(ROOT / 'assets' / name):
            raise ValueError(f'Uncompressed bytes differ for {name}, sha256 {result}')
        staged.replace(dst)
    print(f'Wrote {dst}, uncompressed sha256 {result}', flush=True)


def run(options, work):
    pad_input = options.pad_source
    wanted = TARGETS if 'all' in options.targets else list(dict.fromkeys(options.targets))
    for target in wanted:
        print(f'Preparing {target}', flush=True)
        raw = work / (target + '.raw')
        if target in SINGLE:
            source, flags, name, args = SINGLE[target]
            program = compile_tool(work, source, flags)
            if target == 'insulation':
                with raw.open('wb') as stream:
                    subprocess.run([program, *map(str, args)], stdout=stream, check=True)
            else:
                subprocess.run([program, raw, *map(str, args)], check=True)
        elif target == 'sonic':
            name = 'sonic.gz'
            air = options.sonic_source
            if air is None:
                air = work / 'pressure.air'
                solve = compile_tool(work, 'flow/sonic', (*FAST, '-DFINE'))
                subprocess.run([solve, air], check=True)
            moisture = compile_tool(work, 'flow/moisture', ())
            subprocess.run([moisture, air, raw], check=True)
        elif target in PAD:
            name, flags = PAD[target]
            if pad_input is None:
                pad_input = work / 'grid'
                generate = compile_tool(work, 'flow/pad', (*FAST, '-DMASTER'))
                subprocess.run([generate, pad_input, '19'], check=True)
            verify_pad(pad_input)
            pack = compile_tool(work, 'flow/pack', (*FAST, *flags))
            subprocess.run([pack, pad_input, raw], check=True)
        else:
            raise ValueError(target)
        write_asset(raw, name, options)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('targets', nargs='+', choices=[*TARGETS, 'all'])
    parser.add_argument('--out', required=True, type=Path, help='destination directory mirroring assets/')
    parser.add_argument('--pad-source', type=Path, help='reuse an existing 358-volume MASTER directory')
    parser.add_argument('--sonic-source', type=Path, help='reuse a FINE pressure field before phase change')
    parser.add_argument('--compare', action='store_true', help='require identical unpacked bytes to assets/')
    options = parser.parse_args()
    options.out.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='apollo-fields-', dir=options.out) as tmp:
        run(options, Path(tmp))


if __name__ == '__main__':
    main()
