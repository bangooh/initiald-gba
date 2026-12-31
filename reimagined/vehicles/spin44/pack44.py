"""Select rear rim samples and retain the original phase zero for each pixel."""
from pathlib import Path
import numpy as np,os,sys,struct,csv,ctypes as ct,tempfile,subprocess
HERE=Path(__file__).resolve().parent
def overlays(tmp):
    s=tmp/'steering.s'
    note='' if os.name=='nt' else '.section .note.GNU-stack,"",%progbits\n'
    s.write_text('.section .rodata\n.balign 4\n.global truenoArt\ntruenoArt: .incbin "lamp34/lights.bin"\n.balign 4\n.global turnArt22\nturnArt22: .incbin "garage/turn22/turn.bin"\n' + note)
    so=tmp/'lamps.so'
    pic=[] if os.name=='nt' else ['-fPIC']
    subprocess.run([os.environ.get('CC','cc'),'-O3',*pic,'-shared','-DLAMP34_PORTABLE','-I.','lamp34/test.c',s,'-o',so],check=True)
    f=ct.CDLL(str(so)).readBody34
    f.argtypes=[ct.c_int]*4+[ct.c_void_p];f.restype=None
    return f
def compress(folder,tmp,limit=39100):
    check=overlays(tmp)
    pal=np.fromfile('build/game-car.pal','<u2',count=48)
    rgb=np.stack([(pal>>s&31) for s in (0,5,10)],axis=1).astype('i4')
    dif=((rgb[:,None]-rgb[None,:])**2).sum(axis=2).astype('i4')
    data=[];scores=[]
    for i in range(2,35):
        with np.load(folder/f'r{i}.npz') as z:
            for j in range(53):
                ps=z[f'p{j}'];cs=z[f'c{j}']
                # Rotation never punches holes, repaints bodywork, or overrides a lamp or steering delta.
                allow=(cs>0).all(1)&~((cs>=8)&(cs<=15)).any(1)&~np.isin(cs,[29,30,39]).any(1)
                if len(ps):
                    scratch=np.full(10240,255,'u1')
                    for k in range(-8,9):
                        for lights in range(4):check(i,j,k,lights,scratch.ctypes.data)
                    allow&=(scratch[ps]==255)
                ps=ps[allow];cs=cs[allow]
                if not len(ps):
                    data.append((ps,cs,None,None,None,None));continue
                # At each pixel, approximate the 23 original samples by neutral
                # plus one other colour from that same rotating rim sample.
                err=dif[cs[:,:,None],cs[:,None,:]]
                benefit=err[:,:,0:1]-err
                gain=benefit.clip(min=0).sum(axis=1)
                choice=gain.argmax(axis=1)
                idx=np.arange(len(ps))
                score=gain[idx,choice]
                alt=cs[idx,choice]
                bit=benefit[idx,:,choice]>0
                assert not bit[:,0].any()
                planes=bit[:,1:].astype('u4')@(1<<np.arange(22,dtype='u4'))
                total=err[:,:,0].sum(axis=1)
                data.append((ps,cs,score,alt,planes,total))
                # Make sure narrow, low-contrast views also have animation.
                ranked=score.astype('f8')/(np.mean(score)**.35)
                order=np.argsort(-ranked,kind='stable')
                for v,k in enumerate(order[:76]):
                    if score[k]:scores.append((int(v<min(6,len(ps))),ranked[k],len(data)-1,k))
    kept=[[] for x in data]
    for _,_,j,k in sorted(scores,reverse=True)[:limit]:kept[j].append(k)
    bank=bytearray(len(data)*4)
    rows=[]
    for j,((ps,cs,score,alt,planes,total),keys) in enumerate(zip(data,kept)):
        n=len(keys);m,pose=divmod(j,53)
        if n:
            assert len(bank)%4==0 and len(bank)//4<=65535
            struct.pack_into('<I',bank,j*4,n<<16|len(bank)//4)
            keys.sort()
            d0=cs[keys,0].astype('<u4')
            cmd=planes[keys]|(alt[keys].astype('<u4')<<22)|(d0<<28)
            bank.extend(cmd.astype('<u4').tobytes())
            bank.extend((ps[keys]|((d0>>4)<<14)).astype('<u2').tobytes())
            bank.extend(bytes(-len(bank)%4))
        rows.append((m+2,pose+166,len(ps),n,int(total.sum()) if len(ps) else 0,int(score[keys].sum()) if n else 0))
    assert len(bank)<262144
    (HERE/'rear.bin').write_bytes(bank)
    with (HERE/'rear.csv').open('w') as f:
        w=csv.writer(f);w.writerow(('model','heading','candidates','animated','static_sse','recovered_sse'));w.writerows(rows)
    print('23-phase rear pixels, models 2..34:',len(bank),'bytes, fields sums',np.sum(rows,axis=0),'visible poses',sum(r[3]!=0 for r in rows))
if __name__=='__main__':
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=os.name=='nt') as d:
        compress(Path(sys.argv[1]),Path(d),int(sys.argv[2]) if len(sys.argv)>2 else 39100)
