"""Project all purchased parts and all basic tuning stages using Native."""
from pathlib import Path
from functools import lru_cache
import sys,json,struct,subprocess,re
import numpy as np
from scipy.spatial import cKDTree
from pack import pack

HERE=Path(__file__).resolve().parent
ROOT=HERE.parent
sys.path.insert(0,str(ROOT/'garage/preview'))
import preview as pre
W,H=pre.W,pre.H

def assemblies(car,read,root,native,courses):
    base='original_models/'+car['folder']+'/'
    for f in ('material_layout.bin','assembly_parts.bin'):
        (root/f).write_bytes(read(base+f))
    trig=native/'data/original_physics/fsca_table.bin'
    args=[root/'produce',str(car['car_index']),root,trig]
    if courses:args.append('courses')
    blob=subprocess.check_output(args)
    stock=read(base+'appearance_v2/color_00/state_0.idasasm')
    pos=0
    while pos<len(blob):
        s,v,n,word=struct.unpack_from('<4I',blob,pos)
        pos+=16
        key=[s,v]
        if courses:
            key=list(blob[pos:pos+10])
            pos+=10
        asm=stock[:12]+struct.pack('<I',n)+blob[pos:pos+n*68]
        pos+=n*68
        if not v:
            current=np.frombuffer(asm,'<f4',offset=16).reshape(-1,17)
            actual=np.frombuffer(stock,'<f4',offset=16).reshape(-1,17)
            assert np.array_equal(current[:,0],actual[:,0])
            assert np.max(abs(current[:,1:]-actual[:,1:]))<2e-6
        yield key,v,asm
    assert pos==len(blob)

def main(native,tmp):
    read,files=pre.assets(native)
    cars=json.loads(read('original_models/car_catalog.json'))['cars']
    draw=pre.renderer(tmp)
    blob=(ROOT/'garage/preview/preview.bin').read_bytes()
    for i,car in enumerate(cars):
        assert car['car_index']==i
        anchor=np.frombuffer(blob,'u1',H*W,36+i*H*W).reshape(H,W)
        pal=np.frombuffer(blob,'<u2',(blob[i+1]-blob[i])*256,36+H*W*35+512*blob[i]).reshape(-1,256)
        rgb=np.stack([(pal>>k)&31 for k in (0,5,10)],axis=2).astype('f4')*255/31
        tree=cKDTree(rgb[:,1:].transpose(1,0,2).reshape(255,-1))
        load=lru_cache(None)(read)
        for courses in (False,True):
            rig=[];keys=[];images=[anchor]
            for key,value,asm in assemblies(car,read,tmp,native,courses):
                def take(p):
                    return asm if p.endswith('state_0.idasasm') else load(p)
                batches,col=pre.assemble(take,files,car)
                img=pre.render(draw,batches,col,rig)
                del batches
                if not value:
                    normal=img.astype('i2')
                    continue
                # Keep the R23 image exactly outside visible differences. Fit
                # each new color jointly to all existing paint-specific palettes.
                present=img[0,:,:,3]>=110
                changed=np.abs(normal[:,:,:,:3]-img[:,:,:,:3]).max(axis=(0,3))>=9
                use=present&(changed|(anchor==0))
                out=anchor.copy()
                out[~present]=0
                vec=img[:,use,:3].transpose(1,0,2).reshape(use.sum(),len(col)*3)
                if len(vec):out[use]=1+tree.query(vec)[1]
                images.append(out)
                keys.append(key)
            bank='course' if courses else 'car'
            np.savez_compressed(tmp/f'{bank}{i}.npz',stack=np.stack(images),parts=np.array(keys,'u1'))
        print(i,car['folder'],flush=True)
    text=(ROOT/'tune22/shop_data.h').read_text()
    counts=[int(x) for x in re.findall(r'\{\d+,(\d+),',text.split('tuneModels22')[1].split('};')[0])]
    assert len(counts)==35
    pack(tmp,HERE,counts)

if __name__=='__main__':
    main(*map(Path,sys.argv[1:]))
