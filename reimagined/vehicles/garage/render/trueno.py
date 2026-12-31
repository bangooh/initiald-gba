"""Bake ID 0 from all four stock assemblies. Run after make.py with 53 poses."""
import sys,struct,tempfile,csv
from pathlib import Path
import numpy as np
from make import HERE,source,assemble,draw_car,fit,tools,compact,spans

def turned(model,axles,step):
    if not step:return model
    # original_car_assembly.cpp: Y rotation after translation, before the
    # per-side wheel orientation. Front rims, tires and front hubs turn together.
    a=-np.pi*.235*step/8  # Local +X points left on screen.
    c,s=np.cos(a),np.sin(a)
    rot=np.array(((c,0,s),(0,1,0),(-s,0,c)),np.float32)
    p=model[0].copy()
    for sl,pivot in axles:
        p[sl,:3]=(p[sl,:3]-pivot)@rot.T+pivot
        p[sl,5:8]=p[sl,5:8]@rot.T
    # Shadow footprint and camera fit are fixed across lock and light states.
    return (p,*model[1:])

def difference(before,after):
    old,new=compact(before),compact(after)
    use=np.flatnonzero(old!=new)
    data=bytearray()
    if len(use):
        for run in np.split(use,np.flatnonzero(np.diff(use)>2)+1):
            a,b=run[0],run[-1]+1
            data.extend(struct.pack('<HH',a*4,b-a))
            data.extend(new[a:b].tobytes())
    data.extend(bytes(4))
    return bytes(data)

def replay(canvas,blob,word):
    off=word*4
    while True:
        dst,n=struct.unpack_from('<HH',blob,off)
        if not n:break
        off+=4
        assert dst%4==0 and dst+4*n<=10240
        canvas[dst:dst+4*n]=blob[off:off+n*4]
        off+=4*n

def bake(read,car,dest,lib,lookup):
    assert car['folder']=='toyota_ae86t'
    base=assemble(read,car)
    camera=fit(base[0][:,:3],0)
    angles=range(-26,27)
    reference=[draw_car(lib,base,camera,i,lookup) for i in angles]
    assert (dest/'player.bin').read_bytes().startswith(b''.join(map(spans,reference)))
    data=bytearray(4*53*18*4)
    shared={}
    def store_patch(a,b):
        diff=difference(a,b)
        if diff not in shared:
            shared[diff]=len(data)//4
            data.extend(diff)
        return shared[diff]
    rows=[]
    for lights in range(4):
        axles=[]
        model=assemble(read,car,lights,axles)
        assert len({tuple(p) for _,p in axles})==2
        variants=[turned(model,axles,k) for k in range(-8,9)]
        for j,angle in enumerate(angles):
            straight=draw_car(lib,model,camera,angle,lookup)
            assert lights!=1 or np.array_equal(reference[j],straight)
            table=[store_patch(reference[j],straight)]
            pixels=[]
            for step,pose in enumerate(variants):
                frame=draw_car(lib,pose,camera,angle,lookup) if step!=8 else straight
                table.append(store_patch(straight,frame))
                # Check the same two overlays, including cleared pixels, as on ARM.
                view=bytearray(compact(reference[j]).tobytes())
                replay(view,data,table[0])
                replay(view,data,table[-1])
                assert view==compact(frame).tobytes()
                pixels.append(int(np.count_nonzero(frame!=straight)))
            struct.pack_into('<18I',data,72*(53*lights+j),*table)
            rows.append([lights,angle+192,int(np.isin(straight,[29,30,39]).sum()),*pixels])
        print('Trueno',lights,len(data),'bytes',len(shared),'distinct patches',flush=True)
    (dest/'trueno.bin').write_bytes(data)
    with (dest/'trueno.csv').open('w') as f:
        out=csv.writer(f)
        out.writerow(['state','angle','lamps']+['delta_'+str(i) for i in range(-8,9)])
        out.writerows(rows)

if __name__=='__main__':
    read,catalog=source(Path(sys.argv[1]))
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=sys.platform=='win32') as tmp:
        bake(read,catalog[0],HERE,*tools(tmp))
