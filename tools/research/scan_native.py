#!/usr/bin/env python3
"""Find every call to a script native in every room, with context.

    python3 scan_native.py ROOM_DIR NATIVE [--context N] [--rooms PREFIX]

Prints room, KGR offset, thread, segment and instruction index of each call,
plus the N instructions before and after it (default 8). Identical code that
appears in several room sets is shown once. Start here when you want to know
"which scripts do X". Examples:
    python3 scan_native.py ~/kh1work/kh1data/out 281 --rooms al
    python3 scan_native.py ~/kh1work/kh1data/out 571 --context 30
"""
import argparse, glob, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ard import load
from kgr import parse_kgr, OPN

ap = argparse.ArgumentParser()
ap.add_argument('room_dir'); ap.add_argument('native', type=int)
ap.add_argument('--context', type=int, default=8); ap.add_argument('--rooms', default='')
a = ap.parse_args()

def fmt(i, x, op):
    return '%5d %-7s %d' % (i, OPN.get(op, 'op%d' % op), x)

seen = set(); total = 0
for f in sorted(glob.glob(os.path.join(a.room_dir, a.rooms + '*.ard'))):
    room = os.path.basename(f)[:-4]
    b, _ = load(f); p = b.find(b'KGR')
    while p >= 0:
        try:
            ths, _ = parse_kgr(b, p)
        except Exception:
            ths = []
        for t, th in enumerate(ths):
            ins = th['ins']; seg = 0
            for k, (x, op) in enumerate(ins):
                if op == 24 and x == a.native:
                    lo, hi = max(0, k - a.context), min(len(ins), k + a.context + 1)
                    key = (room, tuple(ins[lo:hi]))
                    if key not in seen:
                        seen.add(key); total += 1
                        print('== %s KGR@%x thread %d seg %d k %d' % (room, p, t, seg, k))
                        for i in range(lo, hi):
                            print(('  >' if i == k else '   ') + fmt(i, *ins[i]))
                if op == 5:
                    seg += 1
        p = b.find(b'KGR', p + 3)
print('%d distinct call sites' % total)
