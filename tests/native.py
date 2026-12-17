#!/usr/bin/env python3
"""Build and run the host-side tests with the shipped simulation data."""
import argparse
import gzip
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
CASES = ['physics', 'geometry', 'mirror', 'ocean', 'staging', 'acoustics', 'frost', 'flows']


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--full-pad', action='store_true', help='test the Cinema launch cloud too')
    parser.add_argument('--only', choices=CASES)
    args = parser.parse_args()
    os.chdir(ROOT)
    with tempfile.TemporaryDirectory() as temp:
        def run(test, extra=(), records=()):
            binary = Path(temp) / test
            print('Testing', test, *extra, flush=True)
            subprocess.run([os.environ.get('CXX', 'clang++'), '-std=c++20', '-O2', *extra,
                            Path('tests') / (test + '.cpp'), '-o', binary], check=True)
            if not extra:
                subprocess.run([binary], check=True)
            for mode, name in records:
                print('Checking', name, flush=True)
                with gzip.open(ROOT / 'assets' / name, 'rb') as archive:
                    with subprocess.Popen([binary, mode], stdin=subprocess.PIPE) as child:
                        try:
                            shutil.copyfileobj(archive, child.stdin, 1024 * 1024)
                        finally:
                            child.stdin.close()
                        if child.wait():
                            raise subprocess.CalledProcessError(child.returncode, child.args)

        for case in ([args.only] if args.only else CASES):
            if case == 'flows':
                run(case, records=[('start', 'start.gz'), ('vents', 'vents.gz'), ('pad', 'pad.gz')])
                if args.full_pad:
                    run(case, ['-DFULL_PAD'], [('pad', 'cinema/pad.gz')])
            else:
                run(case)


if __name__ == '__main__':
    main()
