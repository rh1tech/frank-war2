#!/usr/bin/env python3
#
# frank-war2 — rip the music from the Warcraft II CD image (BIN/IMG + CUE,
# Red Book audio tracks after the data track) into IMA-ADPCM WAV files the
# firmware streams from the SD card (src/war2port/w2_music.c).
#
#   tools/rip_music.py CUE OUTDIR [--rate 22050]
#
# Output: OUTDIR/ast<N>.wav for CD track N + 1, so the Tides of Darkness CD's
# tracks 2..17 become ast1..ast16.
#
# Needs ffmpeg (adpcm_ima_wav encoder).
#
# SPDX-License-Identifier: AGPL-3.0-or-later
import argparse, os, re, subprocess, sys

SECTOR = 2352


def msf(s):
    m, sec, f = (int(x) for x in s.split(':'))
    return (m * 60 + sec) * 75 + f


def parse_cue(path):
    tracks = []
    img = None
    cur = None
    for line in open(path, encoding='latin-1'):
        line = line.strip()
        m = re.match(r'FILE\s+"(.+)"', line)
        if m:
            img = os.path.join(os.path.dirname(path), m.group(1))
            continue
        m = re.match(r'TRACK\s+(\d+)\s+(\S+)', line)
        if m:
            cur = {'no': int(m.group(1)), 'type': m.group(2), 'start': None}
            tracks.append(cur)
            continue
        m = re.match(r'INDEX\s+0?1\s+(\S+)', line)
        if m and cur:
            cur['start'] = msf(m.group(1))
    return img, tracks


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('cue')
    ap.add_argument('outdir')
    ap.add_argument('--rate', type=int, default=22050)
    ap.add_argument('--first-ast', type=int, default=1, help='AST number of CD track 2')
    a = ap.parse_args()
    img, tracks = parse_cue(a.cue)
    total = os.path.getsize(img) // SECTOR
    os.makedirs(a.outdir, exist_ok=True)
    with open(img, 'rb') as f:
        for i, t in enumerate(tracks):
            if t['type'] != 'AUDIO':
                continue
            end = tracks[i + 1]['start'] if i + 1 < len(tracks) else total
            f.seek(t['start'] * SECTOR)
            pcm = f.read((end - t['start']) * SECTOR)
            ast = t['no'] - 2 + a.first_ast
            out = os.path.join(a.outdir, 'ast%d.wav' % ast)
            p = subprocess.run(['ffmpeg', '-hide_banner', '-loglevel', 'error', '-y',
                                '-f', 's16le', '-ar', '44100', '-ac', '2', '-i', '-',
                                '-ar', str(a.rate), '-ac', '2', '-c:a', 'adpcm_ima_wav',
                                '-block_size', '2048', out], input=pcm)
            if p.returncode:
                sys.exit('ffmpeg failed on track %d' % t['no'])
            print('track %2d -> %s  %5.1f s  %7d bytes' % (
                t['no'], out, len(pcm) / 4 / 44100, os.path.getsize(out)))


if __name__ == '__main__':
    main()
