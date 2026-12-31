"""Run from Tour: python3 garage/render/make.py Native"""
import ctypes as ct
import os,struct,json,sys,subprocess,tempfile
from pathlib import Path
import numpy as np
from scipy.spatial import cKDTree,ConvexHull
from PIL import Image,ImageDraw
HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[1]
sys.dont_write_bytecode=True
sys.path.insert(0,str(ROOT/'arcade'/'cars'))
from generate import read_mesh,read_textures,palette
W,H,S=128,80,4

def source(native):
    load_dimensions(native)
    data=native/'data'
    def read(key):
        return (data/key).read_bytes()
    return read,json.loads(read('original_models/car_catalog.json'))['cars']

def assemble(read,car,state_id=1,axles=None,rims=None,all_rims=False):
    base='original_models/'+car['folder']+'/'
    path=base+'appearance_v2/color_00/'
    asm=read(path+f'state_{state_id}.idasasm')
    state=json.loads(read(path+f'state_{state_id}.json'))
    plate=np.frombuffer(read(path+'plate.bin'),'<f4',18,20)[-3:]
    mesh=read_mesh(read(car['model'][5:]))
    textures=read_textures(read(car['textures'][5:]))
    offsets=np.cumsum([0]+[t.size for t in textures])
    texture=np.frombuffer(b''.join(t.tobytes() for t in textures),'u1')
    colors=json.loads(read(base+'colors/manifest.json'))['colors']
    def mat(i):
        data=read(base+f'appearance_v2/color_{i:02d}/materials.bin')
        return {(r[0],r[1]):r[29] for r in struct.iter_unpack('<50I',data[16:])}
    mats=[mat(i) for i in range(len(colors))]
    runs=[];points=[];wheel=[];cursor=0
    for draw,info in zip(struct.iter_unpack('<I16f',asm[16:]),state['draws']):
        k,slot=draw[0],info['slot']
        assert k==info['chunk']
        m=np.array(draw[1:],np.float32).reshape(4,4)
        for j,(v,idx,t,c) in enumerate(mesh[k]):
            if not len(idx):continue
            color=mats[0].get((k,j),c)
            ispaint=any(p.get((k,j),c)!=color for p in mats[1:])
            if len(colors)==1:ispaint=(color&0xffffff)==colors[0]['rgb24']
            tex=t<len(textures)
            pos=v[:,1:4]@m[:3,:3].T+m[:3,3]
            norm=v[:,4:7]@m[:3,:3].T
            kind=0
            if ispaint:kind=1
            elif slot==0 and ((c>>24)<245 or tex) and pos[:,1].min()>.32:kind=2
            elif slot in (2,4,193):kind=3
            elif slot in (1,3):kind=4
            if slot in (52,60,61,62,63):wheel.append(pos)
            # AI tune presets use slots 52..58. Keep the original contact
            # shadow source above unchanged so neutral artwork is identical.
            rim = (52 <= slot <= 58) if all_rims else slot==52
            if axles is not None and (slot in (60,61) or (rim and m[2,3]>0)):
                axles.append((slice(cursor,cursor+len(idx)),m[:3,3].copy()))
            if rims is not None and rim:
                rims.append((slice(cursor,cursor+len(idx)),m.copy(),v[:,1:4][idx],v[:,4:7][idx]))
            cursor+=len(idx)
            off,w,h=(offsets[t],textures[t].shape[1],textures[t].shape[0]) if tex else (0,0,0)
            runs.append([len(idx)//3,off,w,h,kind,color])
            points.append(np.column_stack((pos,v[:,7:9],norm))[idx])
    p=np.concatenate(points)
    return p,np.array(runs,'<u4'),texture,plate,state['plate_digits'][-2:],np.concatenate(wheel)

# R39. Settled OriginalHandling chase camera with Native's quantised FOV.
# Native/src/original_chase_camera.cpp and original_car_dimensions.h.
# Focal length 80 / tan(verticalFieldOfView / 2), in 240x160 pixels.
FOCAL39=112.8542099
DEPTH39=4.599998474
RIDE39=[]

def load_dimensions(native):
    import re
    code=(native/'src/original_car_dimensions.h').read_text()
    params=code.split('originalCarRideHeightWords',1)[1].split('}',1)[0]
    values=[int(v,16) for v in re.findall(r'0x([0-9a-fA-F]{8})[uU]',params)]
    if len(values)!=35:
        raise ValueError("Expected 35 stock ride heights")
    RIDE39[:]=np.array(values,'<u4').view('<f4')

def projection(raw,angle,eye):
    c,s=np.cos(angle),np.sin(angle)
    x,y,z=raw.T
    # Local +X faces screen left in the restored model. A positive visual
    # angle turns the nose toward screen right, as in the Tour driving HUD.
    d=DEPTH39+z*c+x*s
    return np.column_stack(((-x*c+z*s)/d,(eye-y)/d,d))

def fit(p,model):
    # Native actor Y = surface origin + ride height - .02 m.
    eye=1.680000067+.02-float(np.float32(RIDE39[model]))
    hull=p[ConvexHull(p).vertices]
    views=[]
    for i in range(-26,27):
        q=projection(hull,np.pi*i/128,eye)[:,:2]*FOCAL39
        # The fixed 128x80 OBJ can't pan off its canvas. A small translation
        # only at large yaw protects the edge without changing either scale.
        x=q[:,0]
        dx=np.clip(0.,-62.-x.min(),62.-x.max())
        assert x.min()+dx>=-62.01 and x.max()+dx<=62.01
        views.append((64.+dx,float(q[:,1].max()-1)))
    return eye,views

def draw_car(lib,model,calib,idx,lookup):
    p,runs,tex,plate,digits,wheel=model
    eye,views=calib
    cx,bottom=views[idx+26]
    a=np.pi*idx/128
    def project(v):
        q=projection(v,a,eye)
        q[:,0]=cx+q[:,0]*FOCAL39
        q[:,1]=-1+q[:,1]*FOCAL39
        return q
    q=p.copy()
    q[:,:3]=project(p[:,:3])
    q[:,5]=-np.cos(a)*p[:,5]+np.sin(a)*p[:,7]
    q[:,7]=np.cos(a)*p[:,7]+np.sin(a)*p[:,5]
    pix=np.zeros((H*S,W*S),dtype='u1')
    z=np.zeros(pix.shape,'f4')
    out=np.zeros((H,W),'u1')
    lib.raster(q.ctypes.data,runs.ctypes.data,len(runs),tex.ctypes.data,lookup.ctypes.data,W*S,H*S,z.ctypes.data,pix.ctypes.data,S)
    lib.reduce(pix.ctypes.data,out.ctypes.data,W,H,S)
    x,y,_=project(plate[None,:])[0]
    contour(out)
    add_plate(out,round(x),round(y),digits,idx)
    add_shadow(out,project,wheel,bottom)
    return out

def contour(out):
    # A one-pixel rim keeps the exhaust and tires visible against dark roads.
    lit=np.isin(out,[29,30,39])
    up=np.roll(lit,1,axis=0);down=np.roll(lit,-1,axis=0)
    out[lit&~down]=30
    out[lit&~up&down]=39
    out[~lit&up&(out!=0)]=31
    glass=(out>=17)&(out<=21)
    out[glass&~np.roll(glass,1,axis=0)]=16
    outline=(out!=0)&((np.roll(out,1,0)==0)|(np.roll(out,-1,0)==0)|(np.roll(out,1,1)==0)|(np.roll(out,-1,1)==0))
    out[outline&~lit]=3
    sill=(out==1)&(np.roll(out,-1,axis=0)==3)&~(np.roll(out,-2,axis=0)==0)
    out[sill]=2

def add_shadow(out,project,wheel,bottom):
    # Approximate the contact shadow from the supplied stock wheels. The
    # previous rear-bumper projection cast a second, oversized black shape.
    half=min(.875,float(np.max(abs(wheel[:,0]))))
    front=wheel[:,2].max()
    back=wheel[:,2].min()-.13
    footprint=np.array([[-half+.12,back],[half-.12,back],[half,back+.13],
         [half,front],[-half,front],[-half,back+.13]])
    foot=np.column_stack((footprint[:,0],np.full(6,wheel[:,1].min()-.008),footprint[:,1]))
    pts=project(foot)[:,:2]
    pts[:,1]=np.minimum(pts[:,1],bottom)
    canvas=Image.new('L',(W,H))
    d=ImageDraw.Draw(canvas)
    for dy,index in [(1,3),(0,2),(-1,1)]:
        ring=[(int(round(x)),int(round(y))+dy) for x,y in pts]
        d.polygon(ring,index)
    shadow=np.asarray(canvas)
    out[out==0]=shadow[out==0]

def add_plate(out,x,y,digits,idx):
    font=('75557','26227','71747','71717','55711','74717','74757','71111','75757','75717')
    plate=np.full((10,16),7,'u1')
    plate[[0,-1]]=6;plate[:,[0,-1]]=6
    plate[1,4:7]=4;plate[1,9:11]=4
    for k,num in enumerate(digits):
        for j,row in enumerate(font[num]):
            for col in range(3):
                if int(row)&(4>>col):plate[3+j,4+5*k+col]=3
    width=round(16-6*abs(idx)/26)
    xpos=np.arange(width)-width//2
    for col,xp in enumerate(xpos):
        yo=y-5+round(np.sin(np.pi*idx/128)*xp*.55)
        out[yo:yo+10,x+xp]=plate[:,int((col+.5)*16/width)]

def compact(out):
    bands=[out[:64].reshape(2,4,8,2,8,8),out[64:].reshape(1,2,8,4,4,8)]
    return np.concatenate([b.transpose(0,3,1,4,2,5).ravel() for b in bands]).view('<u4')

def spans(frame):
    data=compact(frame)
    use=np.flatnonzero(data)
    a=bytearray()
    for run in np.split(use,np.flatnonzero(np.diff(use)>3)+1):
        start,end=run[0],run[-1]+1
        a.extend(struct.pack('<HH',start*4,end-start))
        a.extend(data[start:end].tobytes())
    a.extend(bytes(4))
    return a

def tools(folder):
    path=Path(folder)/'raster.so'
    pic=[] if os.name=='nt' else ['-fPIC']
    subprocess.run([os.environ.get('CXX','c++'),'-std=c++17','-O3',*pic,'-shared',str(HERE/'player.cpp'),'-o',str(path)],check=True)
    lib=ct.CDLL(str(path))
    p=ct.c_void_p;n=ct.c_int
    lib.raster.argtypes=[p,p,n,p,p,n,n,p,p,n];lib.raster.restype=None
    lib.reduce.argtypes=[p,p,n,n,n];lib.reduce.restype=None
    colors=palette()
    valid=np.array([i for i in range(1,48)if i not in (*range(8,16),29,30,39)],'u1')
    tree=cKDTree(colors[valid])
    values=np.indices((32,32,32)).reshape(3,-1).T*8+4
    return lib,valid[tree.query(values)[1]]

HEADINGS = tuple(range(-26,27))

def render_bank(item):
    i,car,angles=item
    model=assemble(loader,car)
    calib=fit(model[0][:,:3],i)
    frames={};report=[]
    for idx in angles:
        frame=draw_car(renderer,model,calib,idx,table)
        yy,xx=np.nonzero(frame)
        paint=int(np.sum((frame>=8)&(frame<=15)))
        lamps=int(np.isin(frame,[29,30,39]).sum())
        detail=spans(frame)
        assert 0<=xx.min()<=xx.max()<W and 0<=yy.min()<=yy.max()<H
        assert frame.max()<48
        frames[idx]=bytes(detail)
        report.append((i,idx+192,xx.min(),xx.max(),yy.min(),yy.max(),paint,lamps,len(detail)))
    print(i,car['folder'],sum(map(len,frames.values())),flush=True)
    return i,frames,report

def package(dest,cars):
    import csv
    dest.mkdir(exist_ok=True,parents=True)
    angles=HEADINGS
    out=bytearray()
    by_data={}
    rows=[]
    report=[]
    for i,frames,logs in cars:
        assert i==len(rows)
        stored={}
        for j in angles:
            a=frames[j]
            if a not in by_data:
                by_data[a]=len(out)
                out.extend(a)
            stored[j]=by_data[a]
        rows.append([stored[j] for j in angles])
        report.extend(logs)
    assert len(rows)==35 and len(out)%4==0
    (dest/'player.bin').write_bytes(out)
    with (dest/'player.h').open('w', newline='\n') as f:
        f.write('// Generated by garage/render/make.py. Byte offsets for angles 166..218.\n')
        f.write('static const unsigned playerOffset20[35][53]={\n')
        for row in rows:f.write('    {'+','.join(str(a) for a in row)+'},\n')
        f.write('};\n')
    with (dest/'player.csv').open('w') as f:
        write=csv.writer(f)
        write.writerow('car angle xmin xmax ymin ymax body brake bytes'.split())
        write.writerows(report)
    print(dest,len(by_data),'unique frames,',len(out),'bytes',flush=True)

def main():
    import argparse
    import multiprocessing as mp
    global loader,renderer,table
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('folder',type=Path)
    parser.add_argument('--jobs',type=int,default=3)
    args=parser.parse_args()
    loader,catalog=source(args.folder)
    angles=HEADINGS
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=os.name=='nt') as tmp:
        renderer,table=tools(tmp)
        jobs=[(i,car,angles) for i,car in enumerate(catalog)]
        if args.jobs>1 and 'fork' in mp.get_all_start_methods():
            # Each worker initializes its own source reader.
            def init():
                global loader
                loader,_=source(args.folder)
            with mp.get_context('fork').Pool(args.jobs,initializer=init) as pool:
                cars=pool.map(render_bank,jobs)
        else:cars=list(map(render_bank,jobs))
    package(HERE,cars)

if __name__=='__main__':main()
