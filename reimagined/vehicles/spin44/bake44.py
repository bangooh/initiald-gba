"""From Tour: python3 spin44/bake44.py <Native> <scratch> [workers]"""
import sys,os,re,struct,tempfile,multiprocessing as mp
from pathlib import Path
import numpy as np
sys.path.insert(0,'garage/wheels25')
from bake import car_data,spin,fs_table,REAR
from make import source,tools,fit,draw_car,compact
def start():
    global read,cars
    read,cars=source(arc)
def render(i):
    output=out/f'r{i}.npz'
    if output.is_file():return
    car=cars[i]
    model,axles,rims=car_data(read,car)
    cam=fit(model[0][:,:3],i)
    views=[spin(model,rims,fs,rear=j) for j in range(REAR)]
    records={}
    with Path('garage/render/player.bin').open('rb') as f:
        for pose in range(53):
            stock=bytearray(10240)
            f.seek(offsets[i][pose])
            while True:
                off,n=struct.unpack('<HH',f.read(4))
                if n==0:break
                stock[off:off+4*n]=f.read(4*n)
            frames=np.stack([compact(draw_car(lib,view,cam,pose-26,lut)).view('u1') for view in views])
            assert frames[0].tobytes()==stock,(i,pose)
            ps=np.flatnonzero(np.any(frames!=frames[0],axis=0))
            records['p%d'%pose]=ps.astype('<u2')
            records['c%d'%pose]=frames[:,ps].T
    np.savez(output,**records)
    print(i,car['folder'],sum(len(records[f'p{k}']) for k in range(53)),max(len(records[f'p{k}']) for k in range(53)),flush=True)
if __name__=='__main__':
    arc=Path(sys.argv[1])
    fs=fs_table(arc)
    out=Path(sys.argv[2]);out.mkdir(parents=True,exist_ok=True)
    offsets=[list(map(int,s.split(','))) for s in re.findall(r'\{([0-9,]+)\}',Path('garage/render/player.h').read_text())]
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=os.name=='nt') as t:
        lib,lut=tools(t)
        order=[33]+[i for i in range(2,35) if i!=33]
        if 'fork' in mp.get_all_start_methods():
            with mp.get_context('fork').Pool(int(sys.argv[3]) if len(sys.argv)>3 else 3,initializer=start) as pool:
                pool.map(render,order,chunksize=1)
        else:
            start()
            for i in order: render(i)
