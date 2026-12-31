"""Build each 144×80 stock preview from the supplied arcade assemblies.
From Tour, python3 garage/preview/preview.py Native
Requires numpy, scipy, Pillow and C++17. No ROM/toolchain dependencies.
"""
import os, sys, tempfile, subprocess, ctypes as ct, json, struct
from pathlib import Path
import numpy as np
from scipy.ndimage import gaussian_filter
from PIL import Image

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(ROOT/'arcade/cars'))
from generate import read_textures, read_mesh
W, H, AA = 144, 80, 4


def assets(native):
    root=native/'data'
    def read(name):
        return (root/name).read_bytes()
    return read,root


def renderer(tmp):
    lib = Path(tmp)/'draw.so'
    pic = [] if os.name == 'nt' else ['-fPIC']
    subprocess.run([os.environ.get('CXX','c++'),'-std=c++17','-O3','-shared',*pic,str(ROOT/'render.cpp'),'-o',str(lib)],check=True)
    draw=ct.CDLL(str(lib)).draw
    draw.argtypes=[ct.c_void_p,ct.c_int,ct.c_void_p,ct.c_int,ct.c_int,ct.c_void_p,ct.c_void_p,ct.c_int,ct.c_int]
    draw.restype=None
    return draw


def triplets(c):
    return np.stack([(c >> k)&255 for k in (16,8,0)],-1).astype(float)


def assemble(read,files,car):
    name=car['folder']
    path=f'original_models/{name}/appearance_v2/'
    asm=read(path+'color_00/state_0.idasasm')
    assert asm[:7]==b'IDAS3A1'
    mats=[]
    for n in range(16):
        key=path+f'color_{n:02}/materials.bin'
        if not (files/key).is_file():break
        raw=read(key)
        assert raw[:7]==b'ID3CMP1'
        mats.append(np.frombuffer(raw,'<u4',offset=16).reshape(-1,50))
    entries=np.stack(mats)[:,:,29]&0xffffff
    changed=np.any(entries!=entries[0],axis=0) if len(entries)>1 else entries[0]==0x43454d
    assert np.unique(entries[:,changed],axis=1).shape[1]==1
    paints=triplets(entries[:,changed][:,0])
    overrides={(int(row[0]),int(row[1])):(int(row[29]),bool(flag))
               for row,flag in zip(mats[0],changed)}
    meshes=read_mesh(read(car['model'][5:]))
    textures=read_textures(read(car['textures'][5:]))
    batches=[]
    for draw in struct.iter_unpack('<I16f',asm[16:]):
        chunk=draw[0]
        matrix=np.array(draw[1:],np.float32).reshape(4,4)
        for i,(verts,idx,tex,col) in enumerate(meshes[chunk]):
            if not len(idx):continue
            color,body=overrides.get((chunk,i),(col,False))
            xyz=verts[:,1:4]@matrix[:3,:3].T+matrix[:3,3]
            normal=verts[:,4:7]@matrix[:3,:3].T
            normal/=np.maximum(1e-6,np.linalg.norm(normal,axis=1)[:,None])
            uv=verts[:,7:9]
            glass=not body and xyz[:,1].min()>.35 and xyz[:,1].max()>.70 and (
                (tex<len(textures) and color==0xff7f7f7f and textures[tex][:,:,3].mean()<235)
                or (tex>=len(textures) and color>>24<255 and np.ptp(xyz[:,1])>.15))
            if body or glass or tex>=len(textures):
                light=(normal@np.array([-.17,.83,.52])).clip(-1,1)
                up=normal[:,1]
                uv=np.column_stack((.49*light+.5,.49*up+.5))
                s=np.linspace(-1,1,128)
                l,n=s[None,:],s[:,None]
                rgb=np.empty((128,128,4),'u1')
                if glass:
                    # The arcade's alpha glass is flattened over a cool cabin.
                    # Use its original geometry and an oblique studio reflection.
                    u=np.clip(.5+xyz[:,0]*.37+xyz[:,2]*.07,.01,.99)
                    v=np.clip((xyz[:,1]-.3)*1.2,.01,.99)
                    uv=np.column_stack((u,v))
                    ray=l+.5*n
                    reflection=32*np.exp(-((ray+.26)/.19)**2)+11*np.exp(-((ray+.55)/.08)**2)
                    lit=(20+13*n+reflection)*(1-.48*np.abs(normal[:,0]).mean())
                    rgb[:,:,:3]=np.clip(lit[:,:,None]*[.68,.98,1.33]+[1,3,9],0,255)
                elif body:
                    # Separate diffuse and specular channels for the OEM paints.
                    rgb[:,:,0]=247
                    rgb[:,:,1]=np.clip(132+88*l+22*n,8,254)
                    glint=40*np.exp(-((n-.37)/.087)**2)+28*np.exp(-((n-.79)/.15)**2)
                    rgb[:,:,2]=np.clip(10+12*n+glint+70*np.exp(-((l-.88)/.09)**2),0,250)
                else:
                    base=triplets(color)
                    shade=.78+.37*l+.1*n
                    rgb[:,:,:3]=np.clip(base*shade[:,:,None]+np.maximum(12*n[:,:,None]+2,0),0,255)
                    rgb[:,:,0][rgb[:,:,0]==247]=246
                rgb[:,:,3]=255
            else:
                rgb=textures[tex].copy()
                rgb[:,:,0][rgb[:,:,0]==247]=246
            batches.append((np.column_stack((xyz,uv))[idx],rgb))
    return batches,paints


def render(draw,batches,paints,rig=None):
    p=np.concatenate([v for v,t in batches])
    v=p[:,:3].copy()
    # A shared rig fixes centering and magnification across part swaps.
    if rig is None:rig=[]
    if not rig:rig.append((v.max(axis=0)+v.min(axis=0))/2)
    v-=rig[0]
    a,e=np.radians([49,13.0])
    x,y,z=v.T
    far=x*np.sin(a)+z*np.cos(a)
    depth=9.0-far*np.cos(e)-y*np.sin(e)
    px=(x*np.cos(a)-z*np.sin(a))/depth
    py=(far*np.sin(e)-y*np.cos(e))/depth
    scale=min(134/np.ptp(px),69/np.ptp(py))
    if len(rig)==1:rig.append((scale,(px.min()+px.max())*.5,(py.min()+py.max())*.5))
    scale,cx,cy=rig[1]
    px=(px-cx)*scale+W*.5
    py=(py-cy)*scale+H*.485
    p[:,0]=(px-W*.5)*depth/(W*.53)
    p[:,1]=(H*.48-py)*depth/(W*.53)
    p[:,2]=depth
    p=np.ascontiguousarray(p,dtype=np.float32)
    buf=np.zeros((H*AA,W*AA),'f4')
    rgb=np.zeros((H*AA,W*AA,3),'u1')
    off=0
    for v,t in batches:
        draw(p.ctypes.data+off*20,len(v)//3,t.ctypes.data,t.shape[1],t.shape[0],
             rgb.ctypes.data,buf.ctypes.data,W*AA,H*AA)
        off+=len(v)
    body=(rgb[:,:,0]==247)
    assert body.sum()>=100*AA**2
    diffuse=rgb[body,1].astype(float)[:,None]/225
    specular=rgb[body,2].astype(float)[:,None]
    # Soft contact shadow projected from each covered column's tire line.
    base=np.where(buf>0,np.arange(H*AA)[:,None],0).max(axis=0)
    floor=np.where(base>0,np.maximum(base,H*AA*.54),0)
    yy=np.arange(H*AA)[:,None]
    alpha=np.where(buf>0,255,0).astype('u1')
    dark=((yy>=H*AA*.55)&(yy<=floor+AA*2)).astype(float)
    shadow=gaussian_filter(dark,(AA*.7,AA*1.4))>.46
    alpha[shadow]=255
    rgb[shadow&(buf==0)]=[4,7,14]
    colors=[]
    for base in paints:
        white=max(0.,(base.min()-135.)/120.)
        light=base*diffuse*(.99-.125*white)+specular*[.86,.96,1.12]
        rgb[body]=np.clip(light,0,255)
        rgba=np.dstack((rgb,alpha))
        small=Image.fromarray(rgba).resize((W,H),Image.Resampling.LANCZOS)
        colors.append(np.asarray(small))
    return np.array(colors)



def index_all(images):
    """Joint median cut over the full (body color × RGB) vector of each pixel.
    One fixed index image. Each finish retains antialiased emblems, wheel arches
    and body highlights without storing another copy of the framebuffer.
    """
    from heapq import heappop, heappush
    mask = images[0,:,:,3] >= 110
    assert not mask[:,[0,-1]].any() and not mask[[0,-1]].any()
    values=images[:,:,:,:3][:,mask].transpose(1,0,2).reshape(mask.sum(),-1)
    values=values.astype(float)*31/255
    groups=[]
    def assign(idx):
        d=values[idx]
        spread=np.ptp(d,axis=0)
        axis=np.argmax(spread)
        heappush(groups,(-spread[axis]**2*len(idx)**.5,int(idx[0]),idx,axis))
    assign(np.arange(len(values)))
    while len(groups)<255:
        score,_,idx,axis=heappop(groups)
        if score==0:
            assign(idx); break
        order=idx[np.argsort(values[idx,axis],kind='stable')]
        midpoint=.5*(values[order[0],axis]+values[order[-1],axis])
        offset=np.searchsorted(values[order,axis],midpoint)
        assign(order[:offset]);assign(order[offset:])
    pal=np.zeros((len(images),256,3),'<u2')
    indexed=np.zeros((H,W),'u1')
    keys=np.zeros(mask.sum(),'u1')
    for i,(_,_,idx,_) in enumerate(groups,start=1):
        keys[idx]=i
        pal[:,i,:]=np.rint(values[idx].mean(axis=0).reshape(-1,3))
    assert keys.min()>0
    indexed[mask]=keys
    err=pal[:,keys,:].transpose(1,0,2).reshape(values.shape)-values
    assert np.abs(err).mean()<.55
    packed=pal[:,:,0]|pal[:,:,1]<<5|pal[:,:,2]<<10
    assert len(set(row.tobytes() for row in packed))==len(images)
    return indexed,packed.astype('<u2')


def generate(folder):
    read,files=assets(folder)
    catalog=json.loads(read('original_models/car_catalog.json'))['cars']
    starts=bytearray(36)
    pix=bytearray()
    palettes=bytearray()
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=os.name=='nt') as tmp:
        draw=renderer(tmp)
        for i,car in enumerate(catalog):
            assert car['car_index']==i
            batches,paints=assemble(read,files,car)
            images=render(draw,batches,paints)
            ids,pal=index_all(images)
            starts[i]=len(palettes)//512
            pix.extend(ids.tobytes())
            palettes.extend(pal.tobytes())
            print(i,car['folder'],len(paints),flush=True)
    starts[35]=len(palettes)//512
    assert len(pix)==35*W*H and len(palettes)==181*512
    (HERE/'preview.bin').write_bytes(starts+pix+palettes)


if __name__=='__main__':
    generate(Path(sys.argv[1]))
