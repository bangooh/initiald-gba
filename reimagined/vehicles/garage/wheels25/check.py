"""Use the production C decoder on every angular pair, lock and heading."""
import ctypes as ct
import os,struct,subprocess,re
from bake import HERE,FRONT,REAR

def harness(tmp):
    asm=tmp/'embed.s'
    note='' if os.name=='nt' else '.section .note.GNU-stack,"",%progbits\n'
    asm.write_text(f""".section .rodata
.balign 4
.global spinArt25
spinArt25: .incbin "{(HERE/'spin.bin').as_posix()}"
{note}""")
    so=tmp/'read.so'
    pic=[] if os.name=='nt' else ['-fPIC']
    subprocess.run([os.environ.get('CC','cc'),'-std=c11','-Wall','-Wextra','-Werror','-O2',*pic,'-shared',asm,
                    HERE/'test.c','-lm','-o',so],check=True)
    dll=ct.CDLL(str(so))
    dll.test25.argtypes=[ct.c_int]*6+[ct.c_void_p]
    dll.counter25.restype=ct.c_uint
    return dll

def read_player(tmp,allg):
    assets=HERE.parent/'render'
    turns=HERE.parent/'turn22'
    asm=tmp/'turn.s'
    note='' if os.name=='nt' else '.section .note.GNU-stack,"",%progbits\n'
    asm.write_text(f""".section .rodata
.balign 4
.global turnArt22
turnArt22: .incbin "{(turns/'turn.bin').as_posix()}"
{note}""")
    lib=tmp/'turn.so'
    pic=[] if os.name=='nt' else ['-fPIC']
    subprocess.run([os.environ.get('CC','cc'),*pic,'-shared','-O2',turns/'test.c',asm,'-o',lib],check=True)
    turn=ct.CDLL(str(lib)).testTurn22
    turn.argtypes=[ct.c_int]*3+[ct.c_void_p]
    turn.restype=None
    refs=[list(map(int,l.split(','))) for l in re.findall(r'\{([0-9,]+)\}',(assets/'player.h').read_text())]
    art=(assets/'trueno.bin').read_bytes()
    def patch(d,r):
        p=4*r
        while True:
            dst,n=struct.unpack_from('<HH',art,p)
            if not n:return
            p+=4
            d[dst:dst+4*n]=art[p:p+4*n]
            p+=4*n
    stock={}
    with (assets/'player.bin').open('rb') as file:
        for car,groups in enumerate(allg):
            for pose in range(53):
                file.seek(refs[car][pose])
                base=bytearray(10240)
                while True:
                    dst,n=struct.unpack('<HH',file.read(4))
                    if not n:break
                    base[dst:dst+4*n]=file.read(4*n)
                rear={x for g in groups[pose] for x,c in g}
                for lock in range(-8,9):
                    front={x for g in groups[(9+lock)*53+pose] for x,c in g}
                    assert not front.intersection(rear)
                    for lights in ([1] if car else [1,0,2,3]):
                        body=bytearray(base)
                        if car:turn(car,pose,lock,ct.addressof(ct.c_char.from_buffer(body)))
                        else:
                            row=struct.unpack_from('<18I',art,72*(lights*53+pose))
                            if lights!=1:patch(body,row[0])
                            if lock:patch(body,row[9+lock])
                        if lights==1:stock[car,pose,lock]={p:body[p] for p in rear|front}
                        # Spin writes must not touch lamp or steering deltas.
                        for x in rear:assert body[x]==base[x]
                        for x in front:assert body[x]==stock[car,pose,lock][x]
    return stock

def verify(tmp,allg,stock):
    dll=harness(tmp)
    for v in range(220*256+1):
        inc=(v*2930235)>>24
        assert dll.counter25(v,0,0,1)==(inc<<16)+inc
    guard=bytes([254])*16
    n=0
    for car,g in enumerate(allg):
        for i in range(53):
            r=[()]+g[i]
            for lock in range(-8,9):
                f=[()]+g[(lock+9)*53+i]
                body=bytearray([253])*10240
                for p,v in stock[car,i,lock].items():body[p]=v
                base=guard+body+guard
                scratch=bytearray(base)
                addr=ct.addressof(ct.c_char.from_buffer(scratch))+16
                prior=0
                for a,fg in enumerate(f):
                    tmpfront=bytearray(base)
                    for x,c in fg:tmpfront[16+x]=c
                    for b,rg in enumerate(r):
                        expected=bytearray(tmpfront)
                        for x,c in rg:expected[16+x]=c
                        prior=dll.test25(car,i,lock,round(a*65536/FRONT),round(b*65536/REAR),prior,addr)
                        assert expected==scratch,(car,i,lock,a,b)
                        n+=1
                assert dll.test25(car,i,lock,0,0,prior,addr)==0 and scratch==base
    print(n,'wheel combinations reproduced, 56321 speeds checked')
