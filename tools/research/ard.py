import struct,sys
def u32(b,o): return struct.unpack_from('<I',b,o)[0]
def load(path):
    b=open(path,'rb').read()
    n=u32(b,0); offs=[u32(b,4+4*i) for i in range(33)]
    return b,offs
def sets(b,offs):
    res=[]
    for i in range(6,32):
        o=offs[i]
        if o==0 or o>=len(b): res.append(None); continue
        ns=u32(b,o); so=[u32(b,o+4+4*k) for k in range(ns)]
        res.append((o,ns,so))
    return res
def actors(b,base,sec0):
    o=base+sec0; n=u32(b,o); out=[]
    for k in range(n):
        r=b[o+4+k*0x78:o+4+(k+1)*0x78]
        name=r[0x68:0x78].split(b'\0')[0].decode('latin1')
        out.append(dict(k=k,idx=struct.unpack_from('<H',r,0)[0],type=struct.unpack_from('<H',r,2)[0],
          ch=struct.unpack_from('<H',r,0x4c)[0],pf=r[0x54],p60=struct.unpack_from('<i',r,0x60)[0],p64=struct.unpack_from('<i',r,0x64)[0],name=name,raw=r))
    return out
if __name__=='__main__':
    b,offs=load(sys.argv[1])
    print('offs',[hex(x) for x in offs])
    for si,s in enumerate(sets(b,offs)):
        if not s: continue
        o,ns,so=s
        print('set',si+6,hex(o),ns,[hex(x) for x in so])
        for a in actors(b,o,so[0]):
            print('  %3d idx=%x type=%x ch=%x pf=%d p60=%d p64=%d %s'%(a['k'],a['idx'],a['type'],a['ch'],a['pf'],a['p60'],a['p64'],a['name']))
