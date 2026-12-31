"""python3 color46/reset.py [--check] from Tour. Store the base colour of
each lamp pixel so a light change need not decode a whole 8bpp body."""
import ctypes,os,sys,struct,subprocess as sp,tempfile
from pathlib import Path
import numpy as np
from generate import LUT
sys.path.insert(0,str(Path('lamp34').resolve()))
from bank import Bank
root=Path(__file__).resolve().parent
bank=Bank()
with tempfile.TemporaryDirectory(ignore_cleanup_errors=os.name=='nt') as tmp:
    asm=Path(tmp)/'lights.s'
    note='' if os.name=='nt' else '.section .note.GNU-stack,"",%progbits\n'
    asm.write_text('.section .rodata\n.balign 4\n.global truenoArt\n'
                   'truenoArt: .incbin "lamp34/lights.bin"\n.balign 4\n'
                   '.global turnArt22\nturnArt22: .incbin "garage/turn22/turn.bin"\n' + note)
    lib=Path(tmp)/'lib.so'
    pic=[] if os.name=='nt' else ['-fPIC']
    sp.run([os.environ.get('CC','cc'),'-I.','-O3',*pic,'-shared','lamp34/test.c',asm,'-o',lib],check=True)
    fn=ctypes.CDLL(str(lib)).readBody34
    def lit(buf,model,pose,lock,light):
        a=bytearray(buf)
        fn(model,pose,lock,light,(ctypes.c_ubyte*len(a)).from_buffer(a))
        return bytes(a)
    offsets=[]
    ops=bytearray()
    count=0
    for model in range(35):
        for pose in range(53):
            base=bank.base(model,pose)
            states=[lit(base,model,pose,0,i) for i in range(4)]
            a=np.frombuffer(b''.join(states),np.uint8).reshape(4,-1)
            positions=np.where((a!=a[1]).any(axis=0))[0]
            offsets.append(len(ops)//2)
            old=-1
            for p in positions:
                while p-old>255:
                    ops+=bytes([255,255])
                    old+=255
                ops+=bytes([int(p-old),LUT[base[p]]])
                old=p
            ops+=bytes(2)
            count+=len(positions)
            for k in range(4):
                restored=bytearray(states[k].translate(LUT))
                i=-1
                for off in range(offsets[-1]*2,len(ops)-2,2):
                    i+=ops[off]
                    c=ops[off+1]
                    if c!=255:restored[i]=c
                assert restored==base.translate(LUT)
    data=struct.pack('<1855I',*offsets)+ops
    if '--check' in sys.argv:assert data==(root/'reset.bin').read_bytes()
    else:(root/'reset.bin').write_bytes(data)
    print('PASS 1855 poses x 4 states;',count,'lamp pixels, restore bytes',len(data))
