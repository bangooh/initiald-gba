"""Read Native car meshes and render rival race-state overlays."""
from pathlib import Path
import json, struct
import numpy as np
from PIL import Image

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent
S = 4
W,H = 64*S,32*S


def read_mesh(raw):
    assert raw[:7] == b'IDAS3M1'
    chunks=[]
    p=16
    for i in range(struct.unpack_from('<I',raw,12)[0]):
        n=struct.unpack_from('<I',raw,p+12)[0]
        p+=112
        chunk=[]
        for j in range(n):
            hdr=struct.unpack_from('<28I',raw,p)
            p+=112
            nv,ni,size=hdr[1:4]
            verts=np.frombuffer(raw,'<f4',nv*11,p).reshape(nv,11)
            p+=44*nv
            indices=np.frombuffer(raw,'<u4',ni,p)
            p+=4*ni+size
            chunk.append((verts, indices, hdr[21], hdr[15]))
        chunks.append(chunk)
    assert p==len(raw)
    return chunks


def read_textures(raw):
    assert raw[:7] == b'IDAS3T1'
    bank=[]
    p=16
    for i in range(struct.unpack_from('<I',raw,12)[0]):
        idx,w,h,n=struct.unpack_from('<4I',raw,p)
        p+=16
        assert idx==i and n==w*h*4
        bank.append(np.frombuffer(raw,'u1',n,p).reshape(h,w,4))
        p+=n
    return bank


def assemble(read, catalog, enemy):
    path=f'original_models/rivals_v2/enemy_{enemy:02d}/'
    info=json.loads(read(path+'manifest.json'))
    car=catalog[info['car']]
    chunks=read_mesh(read(car['model'][5:]))
    bank=read_textures(read(car['textures'][5:]))
    asm=read(path+'state_0.idasasm')
    mat=read(path+'materials.bin')
    assert mat[:7]==b'ID3CMP1' and asm[:7]==b'IDAS3A1'
    colors={(m[0],m[1]):m[29] for m in struct.iter_unpack('<50I',mat[16:])}
    plate=np.frombuffer(read(path+'plate.bin'),'<f4',18,20)[-3:]
    digits=json.loads(read(path+'state_0.json'))['plate_digits'][-2:]
    result=[]
    for draw in struct.iter_unpack('<I16f',asm[16:]):
        chunk=draw[0]
        model=np.array(draw[1:],np.float32).reshape(4,4)
        for j,(v,idx,tex,color) in enumerate(chunks[chunk]):
            if not len(idx):continue
            color=colors.get((chunk,j),color)
            xyz=v[:,1:4]@model[:3,:3].T+model[:3,3]
            uv=v[:,7:9]
            if tex<len(bank):
                texture=bank[tex]
            else:
                rgb=np.array([(color>>s)&255 for s in (16,8,0)])
                # Use the supplied normal vectors to shade the original paint.
                # Quantizing after lighting keeps the glints on darker bodies.
                normal=v[:,4:7]@model[:3,:3].T
                light=(normal@np.array([-.30,.82,-.46])).clip(-1,1)
                uv=np.column_stack((.49*light+.5,np.zeros(len(light))))
                l=np.linspace(-1,1,64)[:,None]
                highlight=np.exp(-((l-.80)/.11)**2)*55
                lit=rgb*(.62+.51*l)+highlight+np.maximum(l,0)*15
                texture=np.empty((1,64,4),'u1')
                texture[0,:,:3]=np.clip(lit,0,255)
                texture[0,:,3]=255
            pts=np.column_stack((xyz,uv))[idx]
            result.append((pts,texture))
    return result, plate, digits, car['folder']


def project(x,y,z,floor,angle):
    # Camera faces the rear (-Z). Turn around the chassis, keeping the
    # tire line fixed and a one-pixel safety margin on the 64px OBJ.
    a=np.radians(angle)
    x,z=x*np.cos(a)+(z+.32)*np.sin(a),z*np.cos(a)-x*np.sin(a)
    depth=12+z
    px=32+26.7*x*10/depth
    py=30-(y-floor)*21*10/depth-(z+1.2)*1.6
    return px,py,depth


def render(draw, model, plate, angle):
    p=np.concatenate([v for v,t in model])
    x,y,z=p[:,:3].T.copy()
    px,py,depth=project(x,y,z,y.min(),angle)
    cx,cy,_=project(*plate,y.min(),angle)
    p[:,0]=(px-32)*depth/(64*.53)
    p[:,1]=(32*.48-py)*depth/(64*.53)
    p[:,2]=depth
    p=np.ascontiguousarray(p,dtype=np.float32)
    rgb=np.zeros((H,W,3),dtype='u1')
    buf=np.zeros((H,W),dtype='f4')
    off=0
    for v,t in model:
        draw(p.ctypes.data+off*20,len(v)//3,t.ctypes.data,t.shape[1],t.shape[0],
             rgb.ctypes.data,buf.ctypes.data,W,H)
        off+=len(v)
    rgba=np.dstack((rgb,((buf>0)*255).astype('u1')))
    image=np.asarray(Image.fromarray(rgba).resize((64,32),Image.Resampling.LANCZOS))
    return image,int(cx),int(cy)


def finish(ids,x,y,digits):
    # Only the final two source digits fit R18's 3x5 plate glyphs.
    font=('75557','26227','71747','71717','55711','74717','74757','71111','75757','75717')
    assert 5<=x<59 and 3<=y<28
    ids[y-2:y+3,x-5:x+5]=7
    for k,d in enumerate(digits):
        for j,bits in enumerate(font[d]):
            for i in range(3):
                if int(bits)&(4>>i):
                    ids[y+j-2,x+k*4+i-3]=3
    # Follow both rear contact points with a tapered two-row shadow.
    foot=np.flatnonzero(ids[26:30].any(axis=0))
    lo,hi=foot.min(),foot.max()
    for row in ids[27:30,lo+2:hi-1]:
        row[row==0]=16
    ids[30,lo:hi+1]=1
    ids[31,lo+3:hi-2]=2
    assert not ids[:,[0,-1]].any()


def palette():
    data=np.fromfile(ROOT/'build/game-car.pal','<u2',count=48)
    return np.stack([(data>>s&31)*255//31 for s in (0,5,10)],axis=1).astype('u1')
