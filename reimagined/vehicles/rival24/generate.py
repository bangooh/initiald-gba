"""From Tour: python3 rival24/generate.py Native"""
from pathlib import Path
import json,os,re,sys,struct,subprocess,tempfile,ctypes as ct
import numpy as np
from scipy.spatial import cKDTree
base=Path(__file__).resolve().parent
sys.path.insert(0,str(Path('arcade/cars').resolve()))
import generate as car

def source(native):
    def read(name):
        base=native if name.startswith('src/') else native/'data'
        return (base/name).read_bytes()
    return read

def render(read):
    catalog=json.loads(read('original_models/car_catalog.json'))['cars']
    active=np.array([i for i in range(1,48) if i not in (*range(8,16),29,30,39)],'u1')
    tree=cKDTree(car.palette()[active])
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=sys.platform=='win32') as tmp:
        lib=Path(tmp)/'render.so'
        pic=[] if sys.platform=='win32' else ['-fPIC']
        subprocess.run([os.environ.get('CXX','c++'),'-std=c++17','-O3','-shared',*pic,'render.cpp','-o',str(lib)],check=True)
        draw=ct.CDLL(str(lib)).draw
        draw.argtypes=[ct.c_void_p,ct.c_int,ct.c_void_p,ct.c_int,ct.c_int,ct.c_void_p,ct.c_void_p,ct.c_int,ct.c_int]
        draw.restype=None
        out=np.empty((31,4,9,2048),'u1')
        for enemy in range(31):
            for state in range(4):
                source=lambda key:read(key.replace('state_0.',f'state_{state}.'))
                model,plate,digits,folder=car.assemble(source,catalog,enemy)
                for pose in range(9):
                    img,x,y=car.render(draw,model,plate,(pose-4)*2.5)
                    ids=active[tree.query(img[:,:,:3])[1]]
                    ids[img[:,:,3]<120]=0
                    car.finish(ids,x,y,digits)
                    out[enemy,state,pose]=ids.reshape(4,8,8,8).transpose(0,2,1,3).reshape(-1)
            print(enemy,folder,[(out[enemy,k]!=out[enemy,k-1]).sum() for k in range(1,4)],flush=True)
        return out

def pack(read,out):
    assert not np.isin(out,[*range(8,16),29,30,39]).any()
    shape=(31,4,9,1024)
    words=out.view('<u2').reshape(shape)
    catalog=json.loads(read('original_models/car_catalog.json'))['cars']
    ref=read('src/original_rival_appearance_catalog.h').decode()
    appearance=[(int(i),list(map(int,re.findall(r'\d+',digits)))) for i,digits in re.findall(r'\{(\d+),\s*\{([\d, ]+)\}\}',ref)]
    setups=[int(n,16) for n in re.findall(r'0x([0-9a-fA-F]{8})u',read('src/original_rival_reflection_config.h').decode())]
    assert len(appearance)==len(setups)==31
    # Read model and paint IDs from rival definitions, group repeated neutral poses.
    models = [a[0] for a in appearance]
    paints = [(v >> 25) & 7 for v in setups]
    slots = {}
    banks = [slots.setdefault(v.tobytes(),len(slots)) for v in out[:,0]]
    table=read('original_rival/tables.bin')
    cut=[int(-struct.unpack_from('<f',table,56+0xc271cac-0xc271618+12*i)[0]*65536) for i in range(32)]
    assert min(cut)>=0 and max(cut)<65536
    # Reverse course 15. The native request compares the accumulated progress
    # index against [1440,2250). Use the same GBA plan distance as refills.py.
    c=json.loads(Path('course.json').read_text())[15]
    assert c['code']=='k_tu' and c['direction']=='REVERSE'
    path=np.frombuffer(read('courses/k_tu_path.bin'),'<f4',offset=8).reshape(-1,3)[::-1].astype(float)
    path=path[c['start']:c['start']+c['goal']+1,::2]
    station=np.r_[0,np.cumsum(np.linalg.norm(np.diff(path,axis=0),axis=1))]
    assert round(station[-1])==c['gates'][-1]
    pos=np.rint(station[[1440,2250]]*4096).astype(int)
    report=['enemy,car,folder,paint,config,plate_digits,bank,day_brake_px,night_px,night_brake_px']
    start=[];payload=[];shared={};largest=0
    for enemy in range(31):
        path=f'original_models/rivals_v2/enemy_{enemy:02d}/'
        manifest=json.loads(read(path+'manifest.json'))
        info=json.loads(read(path+'state_0.json'))
        model,digits=appearance[enemy]
        assert model==manifest['car']==models[enemy]==info['car_index']
        assert manifest['enemy']==info['enemy_id']==enemy
        assert info["config_word"]==setups[enemy]
        assert info['plate_digits']==digits
        # manifest.color is the neutral capture base. 24 and 28 override it via bits 25..27.
        assert manifest["color"]==0
        assert (setups[enemy]>>25)&7==paints[enemy]
        assert [row['state'] for row in manifest['lighting_states']]==[0,1,2,3]
        for state in range(4):
            state_data=json.loads(read(path+f'state_{state}.json'))
            assert state_data['plate_digits']==digits and state_data['config_word']==setups[enemy]
            slots={d['slot'] for d in state_data['draws']}
            assert (3 if state&2 else 1) in slots
            assert ((4 if state&2 else 2) in slots)==bool(state&1)
        counts=[int(np.count_nonzero(out[enemy,state]!=out[enemy,0])) for state in (1,2,3)]
        report.append(','.join(map(str,[enemy,model,catalog[model]['folder'],paints[enemy],hex(setups[enemy]),''.join(map(str,digits)),banks[enemy],*counts])))
        for state in range(1,4):
            for pose in range(9):
                src=words[enemy,0,pose]
                dst=words[enemy,state,pose]
                patch=tuple((int(k)<<16)|int(dst[k]) for k in np.nonzero(dst!=src)[0])
                assert not any(v==0 for v in patch)
                if patch not in shared:
                    shared[patch]=len(payload)
                    payload.extend(patch);payload.append(0)
                start.append(shared[patch])
                largest=max(largest,len(patch))
                # Fully replay each overlay on its immutable R19 pose.
                actual=src.copy()
                idx=start[-1]
                while payload[idx]:
                    v=payload[idx];actual[v>>16]=v&65535;idx+=1
                assert np.array_equal(actual,dst)
    assert len(payload)<65536 and len(start)==31*3*9
    (base/'appearance.csv').write_text('\n'.join(report)+'\n')
    with (base/'data.h').open('w', newline='\n') as f:
        print('// Generated by rival24/generate.py. Plate, paint and material presets stay enemy-specific.',file=f)
        print('enum { LIGHT_BEGIN24=%d, LIGHT_END24=%d };'%tuple(pos),file=f)
        def array(name,items,kind='unsigned short',fmt=str):
            print('static const '+kind+' '+name+'[]={',file=f)
            for i in range(0,len(items),12):print('  '+','.join(map(fmt,items[i:i+12]))+',',file=f)
            print('};',file=f)
        array('brakeCut24',cut)
        array('lightIndex24',start)
        array('lightWords24',payload,'unsigned',lambda word:f'0x{word:08x}u')
    print('31×4×9 poses, 279 base frames, 837 overlays, %d unique, %d bytes, %d max writes' %
          (len(shared),4*len(payload)+2*len(start)+2*len(cut),largest))
    print('Tsuchisaka blackout, Q12',*pos)

if __name__=='__main__':
    read=source(Path(sys.argv[1]))
    result=render(read)
    pack(read,result)
    result[:,0].tofile('arcade/cars/cars.bin')
    if len(sys.argv)>2:result.tofile(sys.argv[2])
