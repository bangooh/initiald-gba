"""Convert stock ID 0/1 wheel spin from Native/data."""
from pathlib import Path
import sys,struct,tempfile
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent/'render'))
FRONT,REAR=17,23

def fs_table(native):
    import numpy as np
    raw=(native/'data/original_physics/fsca_table.bin').read_bytes()
    assert raw[:8]==b'ID3FSCA1' and struct.unpack_from('<II',raw,8)==(32768,0x18553798)
    half=np.frombuffer(raw,'<f4',offset=16)
    return np.concatenate([half,-half])

def spin(model,rims,fs,front=0,rear=0):
    import numpy as np
    if not (front or rear):return model
    p=model[0].copy()
    for sl,m,raw,norm in rims:
        i,n=(front,FRONT) if m[2,3]>0 else (rear,REAR)
        if not i:continue
        # OriginalContactFrame packs 16-bit angles. The local spin is
        # reversed for left wheels, after the per-side mount transform.
        counter=(65536*i+n//2)//n
        rad=np.float32(counter)*np.float32(np.pi)*np.float32(1/32768)
        phase=int(rad*np.float32(10430.3779296875))*(-1 if m[0,3]<0 else 1)
        s,c=fs[phase&65535],fs[(phase+16384)&65535]
        rot=np.array(((1,0,0),(0,c,-s),(0,s,c)))
        tr=(m[:3,:3].astype('f8')@rot).astype('f4')
        p[sl,:3]=raw@tr.T+m[:3,3]
        p[sl,5:8]=norm@tr.T
    return (p,*model[1:])

def car_data(read,car,state=1):
    from make import assemble
    axles=[];rims=[]
    model=assemble(read,car,state,axles,rims)
    assert len({tuple(m[:3,3]) for _,m,_,_ in rims})==4
    return model,axles,rims

def generate(native,tmp,selected):
    import numpy as np
    from make import source,tools,fit,draw_car,compact
    from trueno import turned
    read,cars=source(native)
    fs=fs_table(native)
    lib,lut=tools(tmp)
    for i,car in enumerate(cars[:2]):
        if i!=selected:continue
        assert car['folder']==('toyota_ae86t','toyota_ae86l')[i]
        model,axles,rims=car_data(read,car)
        camera=fit(model[0][:,:3],i)
        def draw(view,idx):
            return compact(draw_car(lib,view,camera,idx,lut)).view('u1')
        for axle,n in [('rear',REAR),('front',FRONT)]:
            with (tmp/f'{i}-{axle}.raw').open('wb') as out:
                for lock in ([0] if axle=='rear' else range(-8,9)):
                    variants=[turned(spin(model,rims,fs,**{axle:p}),axles,lock) for p in range(n)]
                    for idx in range(-26,27):
                        base=draw(variants[0],idx)
                        for view in variants[1:]:
                            frame=draw(view,idx)
                            dst=np.flatnonzero(base!=frame).astype('<u2')
                            out.write(bytes([len(dst)])+dst.tobytes()+frame[dst].tobytes())
                    print(car['folder'],axle,lock,out.tell(),flush=True)

def worker(job):
    native,folder,i=job
    dst=folder/str(i)
    dst.mkdir()
    generate(native,dst,i)
    for name in ('front','rear'):
        key=f'{i}-{name}.raw'
        (dst/key).rename(folder/key)


if __name__=='__main__':
    from pack import pack
    import multiprocessing as mp
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=sys.platform=='win32') as tmp:
        tmp=Path(tmp)
        tasks=[(Path(sys.argv[1]),tmp,i) for i in (0,1)]
        if 'fork' in mp.get_all_start_methods():
            with mp.get_context('fork').Pool(min(2,int(sys.argv[2]))) as pool:
                pool.map(worker,tasks)
        else:
            for t in tasks: worker(t)
        pack(tmp)
