# Extract selected KH1 files from the PC hed/pkg archives (format per OpenKH OpenKh.Egs).
import sys, os, struct, hashlib, zlib
MK = bytes.fromhex("7E8897550B06F108EBBB141CD87AEC4134B2A346EF6BFEE1CF53A50512D28E524A80E981B0F0B49CFF0F1513DA734E77BED730E5F65A113767BC836F2776D0CD690D2E514290B8B64CADCE5B1A1FF5AF01F85E3A6E688BE89FC9D9269229C833983254D4442566AC5F9921E48F1DC2D5A462F90261DE59E7079AFA2F953F86D378A775EDD62D6487BDC7C1AAF28C17CB318AC3CC04EE6AAB5C2270CA9E716D85455DB9A9A61047FB827D847BC6E238FC2B0E209DC5F339A8A06558437CE33618724979AED17440C4914F2463BFBA239650B357DF1E03487F354D3EE6A1DD093C3D3B568D932A9B4B0C28B1E0608919DB2CF76CB51B94C0DCEAB70AF416FDA200")
SK = [1,0,0,0,2,0,0,0,4,0,0,0,8,0,0,0,0x10,0,0,0,0x20,0,0,0,0x40,0,0,0,0x80,0,0,0,0x1b,0,0,0,0x36,0,0,0]
assert len(MK) == 256
def genkey(seed):
    k = bytearray(0xb0)
    for i, b in enumerate(seed): k[i] = i if b == 0 else b
    for i in range(40):
        f = k[0xc + i*4: 0x10 + i*4]
        if i % 4 == 0:
            f = bytes([MK[f[1]] ^ SK[i], MK[f[2]] ^ SK[i+1], MK[f[3]] ^ SK[i+2], MK[f[0]] ^ SK[i+3]])
        for j in range(4): k[0x10 + i*4 + j] = k[i*4 + j] ^ f[j]
    return k
def decrypt(key, d):
    d = bytearray(d)
    for idx in range(0, min(len(d), 0x100), 0x10):
        n = min(len(d) - idx, 0x10)
        for i in range(10, -1, -1):
            for j in range(n): d[idx + j] ^= key[0x10*i + j]
    return bytes(d)
def read_asset(pkg, off):
    pkg.seek(off)
    seed = pkg.read(16)
    dlen, rcount, clen, _ = struct.unpack('<iiii', seed)
    pkg.seek(off + 16 + rcount * 0x30)
    n = clen if clen >= 0 else dlen
    data = pkg.read(n)
    if clen > -2: data = decrypt(genkey(seed), data)
    if clen > -1: data = zlib.decompress(data[2:], -15)
    return data
imgdir, out, exts = sys.argv[1], sys.argv[2], tuple(sys.argv[3].split(','))
names = {hashlib.md5(n.strip().encode()).hexdigest().upper(): n.strip() for n in open(os.path.join(os.path.dirname(__file__), 'names.txt')) if n.strip()}
os.makedirs(out, exist_ok=True)
cnt = 0
for part in ('first', 'second', 'third', 'fourth', 'fifth'):
    hed = open(os.path.join(imgdir, f'kh1_{part}.hed'), 'rb').read()
    with open(os.path.join(imgdir, f'kh1_{part}.pkg'), 'rb') as pkg:
        for i in range(0, len(hed), 0x20):
            md5 = hed[i:i+16].hex().upper()
            off, dl, al = struct.unpack_from('<qii', hed, i + 16)
            nm = names.get(md5)
            if not nm or not nm.lower().endswith(exts): continue
            p = os.path.join(out, nm)
            os.makedirs(os.path.dirname(p) or out, exist_ok=True)
            open(p, 'wb').write(read_asset(pkg, off)); cnt += 1
print('extracted', cnt)
