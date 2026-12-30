import struct,sys
from ard import load,sets,actors
OPN={0:'nop',1:'op',2:'jmp',3:'jz',4:'nop4',5:'end',6:'swpop',7:'case==',8:'swend',9:'push',10:'pushv',11:'popv',
12:'pushb',13:'popb',14:'pushw',15:'popw',16:'pushd',17:'popd',18:'n18',19:'n19',20:'n20',21:'push2',22:'req',23:'wait',24:'native',25:'reqwait',
26:'case<',27:'case<=',28:'case>',29:'case>=',30:'pushbit',31:'popbit'}
def s24(x): return x-0x1000000 if x&0x800000 else x
def parse_kgr(b,p):
    assert b[p:p+3]==b'KGR', hex(p)
    nth=struct.unpack_from('b',b,p+0xc)[0]
    q=p+0xd; ths=[]
    for t in range(nth):
        nseg=struct.unpack_from('b',b,q)[0]; code=q+4; q=code
        segs=[];ins=[]
        for s in range(nseg):
            segs.append(len(ins))
            while True:
                w=struct.unpack_from('<I',b,q)[0]; q+=4
                ins.append((s24(w&0xffffff),w>>24))
                if (w>>24)==5: break
        ths.append(dict(code=code,segs=segs,ins=ins,hdr=b[code-4:code]))
    return ths,q
def dis(th,out=sys.stdout,pfx=''):
    segstart={v:k for k,v in enumerate(th['segs'])}
    for i,(a,o) in enumerate(th['ins']):
        if i in segstart: print(pfx+'  -- seg %d'%segstart[i],file=out)
        n=OPN.get(o,'op%d'%o)
        extra=''
        if o in (2,3): extra=' -> %d'%(i+a)
        if o in (12,13,14,15,16,17,30,31) : extra=' [0x%x]'%a
        print(pfx+'  %4d %-7s %d%s'%(i,n,a,extra) + (' (0x%x)'%a if o in (9,21) and abs(a)>255 else ''),file=out)
def program_table(b,s3):
    a,bb,n=struct.unpack_from('<III',b,s3)
    offs=[struct.unpack_from('<I',b,s3+0xc+4*i)[0] for i in range(n+1)]
    return a,bb,offs
if __name__=='__main__':
    f=sys.argv[1]; setno=int(sys.argv[2]); prog=int(sys.argv[3])
    b,offs=load(f); st=sets(b,offs)[setno-6]
    base,ns,so=st; s3=base+so[3]
    a,bb,po=program_table(b,s3)
    p=s3+po[a+bb+1+prog]
    ths,_=parse_kgr(b,p)
    for k,t in enumerate(ths):
        print('thread %d hdr=%s nseg=%d'%(k,t['hdr'].hex(),len(t['segs'])))
        dis(t)
