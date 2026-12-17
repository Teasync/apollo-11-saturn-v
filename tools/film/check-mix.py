"""Check the audio actually heard in a full two-minute export.

verify.py checks tracks, timing and packet continuity. This check compares
decoded samples with the two 48 kHz masters, including radio and silence.
Use --single for the streaming and ProRes editions. Use --exterior for
the phone player's separate mic.m3u8 audio rendition.
"""
import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import numpy as np

RATE = 48000
SECONDS = 120
PROGRAM = os.environ.get('FFMPEG', 'ffmpeg')


def decode(file, index=0, measure=False):
    args = [PROGRAM, '-nostdin', '-hide_banner', '-nostats', '-xerror',
            '-i', file, '-map', f'0:a:{index}']
    if measure:
        args += ['-af', 'ebur128=peak=true:framelog=verbose']
    job = subprocess.run([*args, '-f', 'f32le', '-'], capture_output=True, check=True)
    signal = np.frombuffer(job.stdout, dtype='<f4').reshape(-1, 2)
    assert len(signal) == SECONDS*RATE and np.isfinite(signal).all(), file
    levels = {}
    if measure:
        summary = job.stderr.decode().rsplit('Summary:', 1)[-1]
        for key, name in [('LUFS', 'I'), ('LRA', 'LRA'), ('dBTP', 'Peak')]:
            levels[key] = float(re.search(rf'\b{name}:\s+([-\d.]+)', summary)[1])
    return signal, levels


def mono_check(signal):
    # A short stereo delay can hollow out the roar when a phone sums
    # the channels. Compare (L+R)/2 with the mean power of the capsules
    # in each one-second interval through the end of atmospheric sound.
    spectrum = np.fft.rfft(signal[:54], axis=1)
    worst = {}
    for key, low, high, limit in [('bass', 12, 120, 1.5), ('body', 135, 400, 3),
                                  ('crackle', 400, 5600, 4)]:
        band = spectrum[:, low:high]
        power = (np.abs(band)**2).sum(axis=(1, 2))/2
        mono = (np.abs(band.mean(axis=2))**2).sum(axis=1)
        # Ignore material over 22 dB below the band's strongest second.
        active = power > power.max()*10**(-2.2)
        assert active.any(), ('Missing launch sound', key)
        loss = -10*np.log10(np.maximum(1e-12, mono[active]/power[active]))
        worst[key] = round(float(loss.max()), 2)
        assert loss.max() < limit, ('Mono cancellation', key, loss.max())
    return worst


def audit(mix, movie, index, name):
    original, _ = decode(mix/(name+'.wav'))
    signal, info = decode(movie, index, True)
    assert np.max(np.abs(signal)) < 1 and info['dBTP'] < 0, (name, 'overload', info)
    original = original.reshape(SECONDS, RATE, 2)
    signal = signal.reshape(original.shape)
    power = (original**2).mean((1, 2), dtype='d')
    residual = ((original-signal)**2).mean((1, 2), dtype='d')
    present = np.flatnonzero(power > 1e-5)
    # Check alignment on the strongest one-second interval in each
    # five-second window containing speech or atmospheric sound.
    lags = []
    for t in range(0, SECONDS, 5):
        i = t + np.argmax(power[t:t+5])
        if power[i] <= 1e-5:
            continue
        a, b = [np.fft.rfft(x[i].mean(1), n=2*RATE) for x in (original, signal)]
        c = np.fft.irfft(b*a.conj())
        lag = int(np.argmax(c))
        lags.append(lag-len(c) if lag >= RATE else lag)
    assert lags and max(map(abs, lags)) <= 1, (name, lags)
    snr = 10*np.log10(power.sum()/max(residual.sum(), 1e-24))
    bad = present[residual[present] >= .1*power[present]]
    assert snr > 16 and not bad.size, (name, 'SNR dB', float(snr), 'mismatched seconds', bad.tolist())
    # The last exterior microphone leaves before the orbital shots. AAC
    # transform overlap can extend a few milliseconds beyond that cut.
    if name == 'exterior':
        assert np.max(np.abs(signal[55:])) < 1e-6, 'Sound in vacuum'
    else:
        assert np.count_nonzero(power[55:] > 1e-5) > 12, 'Missing radio reference'
        assert np.mean(signal[55:]**2) > 1e-5, 'Missing radio in space'
    return dict(**info, max_mono_loss_dB=mono_check(signal),
                snr_dB=round(float(snr), 2), active_seconds=len(present),
                alignment_windows=len(lags), max_delay_samples=max(map(abs, lags)))


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('mix', type=Path)
    p.add_argument('movie', type=Path)
    which = p.add_mutually_exclusive_group()
    which.add_argument('--single', action='store_true')
    which.add_argument('--exterior', action='store_true')
    p.add_argument('--json', type=Path)
    args = p.parse_args()
    tracks = ['film'] if args.single else ['exterior'] if args.exterior else ['film', 'exterior']
    result = {name: audit(args.mix, args.movie, i, name) for i, name in enumerate(tracks)}
    text = json.dumps(result, indent=2, allow_nan=False)
    if args.json:
        args.json.write_text(text+'\n')
    print(text)


if __name__ == '__main__':
    main()
