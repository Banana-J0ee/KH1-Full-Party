#!/usr/bin/env python3
"""Build the input files for the offline pattern tests from extracted rooms.

    python3 make_test_inputs.py ROOM_DIR OUT_DIR

ROOM_DIR holds the extracted <world><NN>.ard files. Writes into OUT_DIR:
  vectors.bin  for tests/trinity_test.c: every script thread (found through
               the room program tables) that calls native 281 or 126, with
               the instruction index of each call
  threads.bin  for tests/heal_test.c: every thread of every KGR block found
               anywhere in the room files (u32 count + code words each)
"""
import glob, os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ard import load, sets
from kgr import parse_kgr, program_table

def words(ins):
    return [(x & 0xffffff) | (op << 24) for x, op in ins]

def vectors(rooms, path):
    n281 = n126 = 0
    with open(path, 'wb') as out:
        for f in rooms:
            b, offs = load(f)
            for s in sets(b, offs):
                if not s or s[1] < 4:
                    continue
                base, ns, so = s
                s3 = base + so[3]
                try:
                    a, bb, po = program_table(b, s3)
                except Exception:
                    continue
                if len(po) > 200:
                    continue
                for o in po[a + bb + 1:]:
                    p = s3 + o
                    if b[p:p + 3] != b'KGR':
                        continue
                    try:
                        ths, _ = parse_kgr(b, p)
                    except Exception:
                        continue
                    for th in ths:
                        ins = th['ins']
                        calls = [(k, x) for k, (x, op) in enumerate(ins) if op == 24 and x in (281, 126)]
                        if not calls:
                            continue
                        w = words(ins)
                        out.write(struct.pack('<II', len(w), len(calls)))
                        out.write(struct.pack('<%dI' % len(w), *w))
                        for k, x in calls:
                            out.write(struct.pack('<II', k, x))
                            n281 += x == 281
                            n126 += x == 126
    print('%s: native 281 calls %d, native 126 calls %d' % (path, n281, n126))

def threads(rooms, path):
    n = 0
    with open(path, 'wb') as out:
        for f in rooms:
            b, _ = load(f)
            p = b.find(b'KGR')
            while p >= 0:
                try:
                    ths, _ = parse_kgr(b, p)
                except Exception:
                    ths = []
                for th in ths:
                    w = words(th['ins'])
                    out.write(struct.pack('<I', len(w)))
                    out.write(struct.pack('<%dI' % len(w), *w))
                    n += 1
                p = b.find(b'KGR', p + 3)
    print('%s: %d threads' % (path, n))

if __name__ == '__main__':
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    rooms = sorted(glob.glob(os.path.join(sys.argv[1], '*.ard')))
    if not rooms:
        sys.exit('no .ard files in ' + sys.argv[1])
    os.makedirs(sys.argv[2], exist_ok=True)
    vectors(rooms, os.path.join(sys.argv[2], 'vectors.bin'))
    threads(rooms, os.path.join(sys.argv[2], 'threads.bin'))
