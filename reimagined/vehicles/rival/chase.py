"""Low chase lens for the original 16-section AE86.

Coordinates and palette match art/car.py: X points to the nose, Y to
the right and Z up. The pinhole projection is sampled at pixel centres.
The wheel cylinders rotate about the two kingpins, including Ackermann
correction. Hidden sections are culled offline, each visible sample still
belongs to one of the original 16 height intervals or the road shadow.
"""
import math
import numpy as np
vertical=math.sqrt(1-.435**2)


# Car coordinates are 65/2.44 units per metre (65 units between axles).
# Match the road camera eye. Use one focal length through a slide.
# Derive pixel aspect once for the 3:2 LCD. Dusk and night share all rays.
UNIT=65/2.44
BACK=4.60*UNIT
EYE=1.68*UNIT
FY=80/math.tan(1.23336589/2)
FX=FY*1.125

def rays(angle):
    yaw=(angle-192)*math.pi/128
    c,s=math.sin(yaw),-math.cos(yaw)
    # The camera aims at the car's pivot. Restrict horizontal recentering
    # to the amount required by the 128px-wide GBA composite.
    corners=[(x,w*side) for x,w in [(-57.4,20.4),(-54,21.6),(-47,22.4),
        (47,22.4),(54,21.6),(57,20),(14,25.7)] for side in (-1,1)]
    bounds=[FX*(c*x-s*y)/(BACK-s*x-c*y) for x,y in corners]
    low,high=min(bounds),max(bounds)
    origin=max(2-low,min(126-high,64-.28*(high+low)))
    # A very small roll of the car across the camera, not a 2-D sprite
    # transform. Both tyre cylinders use the same rays as the sheet metal.
    roll=-.042*math.sin(yaw*3.0)
    C,S=math.cos(roll),math.sin(roll)
    yy,xx=np.mgrid[:128,:128].astype('f')
    x,y=xx+.5-origin,yy+.5-64
    u=(C*x+S*y)/FX
    v=(40+C*y-S*x)/FY
    return (s*BACK,c*BACK,EYE),(c*u-s,-s*u-c,-v)


def section(z):
    return np.clip(np.floor(z*(vertical/2))+1,1,16).astype('B')


def body(angle):
    (cx,cy,cz),(dx,dy,dz)=ray=rays(angle)
    frame=np.zeros((128,128),'B')
    layers=np.zeros_like(frame)
    depth=np.full_like(dx,1e5)
    # A plane n.p = k in body space. Evaluate its physical coverage below.
    def face(nx,ny,nz,k):
        divisor=nx*dx+ny*dy+nz*dz
        t=(k-nx*cx-ny*cy-nz*cz)/np.where(abs(divisor)<1e-6,1e-6,divisor)
        x,y,z=cx+t*dx,cy+t*dy,cz+t*dz
        level=section(z)
        def paint(m,ink):
            show=m&(t>35)&(t<depth+.0008)
            frame[show]=ink
            layers[show]=level[show]
            depth[show]=t[show]
        return x,y,z,paint
    # Tight contact shadow. The dark core sits underneath the two axles.
    x,y,z,paint=face(0,0,1,0)
    r=(np.maximum(abs(x+6)-40,0)/14)**2+(np.maximum(abs(y)-14.5,0)/9)**2
    paint(r<1,40)
    paint(r<.81,41)
    paint(r<.59,43)
    layers[:]=0
    # Flat floor and wheel-well interiors.
    x,y,z,paint=face(0,0,1,5.2)
    paint((abs(x)<46)&(abs(y)<16),1)
    for side in (-1,1):
        x,y,z,paint=face(0,side,0,15)
        paint((abs(x)<49)&(z>5.3)&(z<20),1)
        # Inner arch lining between the fender and the tire shoulder.
        x,y,z,paint=face(0,side,0,21.25)
        wheel_delta=np.minimum(abs(x-32.4),abs(x+32.6))
        paint((wheel_delta**2+(z-8.15)**2<9.95**2)&(z>6),1)
        x,y,z,paint=face(0,side,0,22.16)
        paint(((x-32.4)**2+(z-8.15)**2<9.61**2)&(z>11.7),1)
        x,y,z,paint=face(0,side,0,22.4)
        arch=np.minimum(abs(x-32.4),abs(x+32.6))
        rr=arch**2+np.maximum(0,z-8.15)**2
        high=22.1-np.maximum(x-15,0)*.109-np.maximum(-x-30,0)*.037
        m=(x>-48)&(x<48)&(z>5.3)&(z<high)&(rr>9.05**2)
        paint(m,2)
        paint(m&(z>7.2)&(z<8.1),4)
        paint(m&(z>10.8),3)
        paint(m&(z>12.5),1)
        paint(m&(z>13.6),11)
        paint(m&(z>16.1),10)
        paint(m&(z>19.2),8)
        paint(m&(z>13.6)&((abs(x+16.5)<.6)|(abs(x-16)<.5)),14)
        paint(m&(x>-14.8)&(x<-9.8)&(z>16.8)&(z<18.1),2)
        paint(m&(x>43)&(x<46)&(z>14.5)&(z<16.5),27)
        paint(m&(rr<9.85**2),1)
        # Slanted end caps to connect the flank and tail to each bumper.
        for sign in (-1,1):
            x,y,z,paint=face(.25*sign,side,0,34.4)
            outer=sign*x
            m=(outer>=48)&(outer<55)&(z>8)&(z<(20.9 if sign<0 else 18.4))
            paint(m,2)
            paint(m&(z>11.3),4)
            paint(m&(z>13.3),11)
            paint(m&(z>18.5),8)
            if sign<0:
                paint(m&(outer>52)&(z>14.4)&(z<19.6),31)
                paint(m&(outer>52.6)&(z>15.1)&(z<19),27)
            else:
                paint(m&(outer>51.8)&(z>14)&(z<17.8),27)
            x,y,z,paint=face(.44*sign,side,0,45.4)
            m=(sign*x>=51.8)&(sign*x<57)&(z>7.25)&(z<13.7)
            paint(m,2)
            paint(m&(z>10.8),3)
            paint(m&(z>12.4),5)
        # Cabin rail and continuous side glass narrowing towards the roof.
        x,y,z,paint=face(0,side,.243,25.56)
        lead=19.1-1.245*(z-21.2)
        trail=-50.6+1.71*(z-21.2)
        pane=(z>=20.8)&(z<35.2)&(x<lead)&(x>trail)
        paint(pane,2)
        paint(pane&(x<trail+5.9),10)
        paint(pane&(x<trail+1.4),12)
        paint(pane&(x>lead-2.1),11)
        glass=pane&(x>trail+7.0)&(x<lead-3.5)&(z<32.7)&(z>22.4)&(abs(x+15.5)>1.5)
        paint(glass,17)
        paint(glass&((x+z*.53)%32<17),18)
        paint(glass&((x+z*.53)%32<6),19)
        paint(glass&((x+z*.53)%32<2),20)
        paint(glass&(z<24),16)
        paint(pane&(z>33.55),8)
        # Wing mirrors. Glass and a dark stalk.
        x,y,z,paint=face(1,0,0,10.4)
        a=y*side
        mirror=(a>19.5)&(a<25.7)&(z>=21.15)&(z<=24.6)
        paint(mirror,1)
        paint(mirror&(a>21.1)&(a<25.1)&(z>=22)&(z<=23.9),14)
        x,y,z,paint=face(0,side,0,25.7)
        paint((x>10.4)&(x<14)&(z>=21.5)&(z<24.5),2)
    # Upper fender surface and hatch shelf.
    x,y,z,paint=face(0,0,1,21.1)
    a=abs(y)
    m=(x>-54.9)&(x<=15)&(a<22.45-np.maximum(-x-48,0)*.25)
    paint(m,9)
    paint(m&(a>21),11)
    x,y,z,paint=face(0,0,1,20.78)
    paint((x>11)&(x<19.8)&(abs(y)<22.2),11)
    x,y,z,paint=face(.108,0,1,22.72)
    a=abs(y)
    m=(x>14.6)&(x<54.7)&(a<22.4-np.maximum(x-48,0)*.25)
    paint(m,8)
    paint(m&(a>19),11)
    paint(m&(abs(a-17.8)<.55),13)
    # Conceal the front windshield behind the pillar at normal chase yaw.
    x,y,z,paint=face(1,0,1.245,45.5)
    a=abs(y)
    m=(z>20.95)&(z<35.2)&(a<25.62-.243*z)
    paint(m,2)
    paint(m&(a<24-.243*z),18)
    # Rear glass. Reflection bands, window gasket and rear wiper are all
    # on the sloping physical hatch plane.
    x,y,z,paint=face(1,0,-1.71,-86.852)
    a=abs(y)
    w=25.56-.243*z
    m=(z>21.05)&(z<35.3)&(a<w+.22)
    paint(m,10)
    paint(m&(a<w-1.27),1)
    glass=m&(z>22.25)&(z<33.7)&(a<w-2.18)
    paint(glass,17)
    paint(glass&(z>25.3),18)
    paint(glass&(z>30.5),19)
    streak=y+.94*(z-26)
    paint(glass&(streak<-6),18)
    paint(glass&(streak<-10),19)
    paint(glass&(streak<-13)&(streak>-15),21)
    paint(glass&(streak>11)&(streak<14),20)
    paint(glass&(z<23.5),16)
    paint(glass&(abs(z-(23.1+.13*(y+2)))<.31)&(y>-2.2)&(y<14.7),1)
    paint(glass&(abs(z-(24.8+.043*(y-8)))<.27)&(y>1.1)&(y<15.7),2)
    paint(glass&(abs(y+2)<1)&(z<23.5),1)
    # Rolled roof edge.
    x,y,z,paint=face(0,0,1,35.15)
    m=(x>=-26.9)&(x<=1.9)&(abs(y)<=17.2)
    paint(m,9)
    paint(m&(abs(y)>15.9),11)
    paint(m&(x<-25.6),7)
    # Two-level rubber rear lip.
    x,y,z,paint=face(0,0,1,22.9)
    paint((x>-55.5)&(x<-50.4)&(abs(y)<20.35),10)
    x,y,z,paint=face(1,0,0,-55.5)
    a=abs(y)
    m=(a<20.35)&(z>20.5)&(z<22.9)
    paint(m,2)
    paint(m&(z>22.1),8)
    # Rear lamp panel, recessed registration plate, number and rear bumper.
    x,y,z,paint=face(1,0,0,-55)
    a=abs(y)
    m=(a<20.75)&(z>=12.35)&(z<21.1)
    paint(m,1)
    paint(m&(z>=20),11)
    paint(m&(z>19.85)&(a<19.55),10)
    paint(m&(z>19.8)&(a<3.4),14)
    paint(m&(z>13.5)&(z<14.3),3)
    lights=m&(a>7.2)&(a<20.2)&(z>14.4)&(z<19.7)
    paint(lights,31)
    paint(lights&(z>15.1),30)
    paint(lights&(z>16.0)&(z<18.9),29)
    paint(lights&(z>17.3)&(z<18.3)&(a<14.4)&(a>8.5),39)
    paint(lights&(a>15.45)&(z>15.1),28)
    paint(lights&(a>15.45)&(z>17.1)&(z<18.5),27)
    paint(lights&(a<10.0)&(z<16.6)&(z>15),10)
    paint(lights&(z>15.8)&(z<16.35),31)
    paint(lights&(a>14.95)&(a<=15.46),31)
    paint(m&(a<5.9)&(z>=13.8)&(z<19.3),5)
    plate=m&(a<5.35)&(z>=14.0)&(z<19.0)
    paint(plate,10)
    paint(plate&(z>18.16)&(a<2.45)&((y%1.25)<.82),14)
    for off,code in ((-3.56,'75757'),(.62,'74757')):
        u=(y-off)/.98
        v=(17.8-z)/.67
        for i,b in enumerate(code):
            for j in range(3):
                if int(b)&(4>>j):paint(plate&(u>=j)&(u<j+1)&(v>=i)&(v<i+1),15)
    paint(plate&(a>4.1)&(a<4.7)&(z>17.5)&(z<18.2),4)
    x,y,z,paint=face(1,0,0,-57)
    a=abs(y)
    m=(a<20.38)&(z>7.25)&(z<=13.7)
    paint(m,2)
    paint(m&(z>11.3),3)
    paint(m&(z>12.5),5)
    paint(m&(z>11.75),12)
    paint(m&(z>12.5),10)
    paint(m&(z<8.35),1)
    paint(m&(a>14.1)&(a<18.1)&(z>9.6)&(z<10.8),30)
    paint(m&(a<9.1)&(z<10.75),1)
    # Exhaust tip and suspension, under the rear valance.
    x,y,z,paint=face(1,0,0,-53.7)
    paint((abs(y)<18.35)&(z>5.8)&(z<8.9),1)
    # Cylindrical muffler body between the valance and the chrome rim.
    x,y,z,paint=face(0,0,1,5.6)
    paint((x>-57.4)&(x<-45.8)&(abs(y+13.1)<1.55),1)
    for side in (-1,1):
        x,y,z,paint=face(0,1,0,-13.1+side*1.5)
        paint((x>-57.4)&(x<-46)&(z>5.0)&(z<8),2)
    x,y,z,paint=face(1,0,0,-57.4)
    rr=(y+13.1)**2+(z-6.1)**2
    paint(rr<1.58**2,6)
    paint(rr<1.02**2,1)
    for side in (-1,1):
        wheel(frame,layers,depth,ray,side,False,0)
    return frame,layers,depth,ray


def wheel(frame,layers,depth,ray,side,front,step):
    # Camera rays in a steered cylinder's local space. Forward along U,
    # outward along V. The closest of the tread and sidewall is visible.
    (cx,cy,cz),(dx,dy,dz)=ray
    lock=math.radians(5.2875*step)
    w=math.atan2(math.sin(lock),math.cos(lock)-side*(.685/2.44)*math.sin(lock))
    c,s=math.cos(w),math.sin(w)
    hx,hy,hz=(32.4 if front else -32.6),.685*UNIT*side,8.15
    a=c*(cx-hx)+s*(cy-hy)
    b=-s*(cx-hx)+c*(cy-hy)
    e=cz-hz
    du,dv,dh=c*dx+s*dy,-s*dx+c*dy,dz
    q=du**2+dh**2
    m=a*du+e*dh
    discr=m**2-q*(a*a+e*e-8.35**2)
    dd=np.sqrt(np.maximum(0,discr))
    lo,hi=(-m-dd)/q,(-m+dd)/q
    # Use both end caps so the inside face remains occluded under the car.
    denom=np.where(abs(dv)<1e-6,1e-6,dv)
    t1,t2=(-3.65-b)/denom,(3.65-b)/denom
    start=np.minimum(t1,t2)
    t=np.maximum(lo,start)
    show=(discr>=0)&(t<=np.minimum(hi,np.maximum(t1,t2)))&(t<depth)&(t>35)
    if not show.any():return
    tread=(lo>start)[show]
    u,v,h=(a+t*du)[show],(b+t*dv)[show],(e+t*dh)[show]
    radius=u*u+h*h
    ink=np.full(h.shape,1,'B')
    ink[tread&(abs(v)<3.05)]=4
    ink[tread&(abs(v)<3.05)&(h>0)]=5
    ink[tread&((abs(abs(v)-1.48)<.48)|(abs(v)<.3))]=1
    ink[tread&((np.arctan2(h,u)*3.8)%1<.25)&(abs(v)>2)]=2
    face=~tread
    ink[face&(radius<7.6**2)]=2
    ink[face&(radius<6.1**2)]=1
    outer=face&(v*side>0)
    ink[outer&(radius<5.72**2)]=6
    ink[outer&(radius<5.55**2)&(h>0)]=7
    ink[outer&(radius<4.75**2)]=1
    spoke=outer&(np.cos(8*np.arctan2(h,u)+.5)>-.02)&(radius<4.4**2)
    ink[spoke]=4
    ink[spoke&(h>=0)]=5
    ink[outer&(radius<2.2**2)]=3
    ink[outer&(radius<1.15**2)]=7
    depth[show]=t[show]
    frame[show]=ink
    layers[show]=section(h+hz)


def project_car(geometry,step):
    pixels,levels,depth,ray=geometry
    pixels,levels,depth=pixels.copy(),levels.copy(),depth.copy()
    for side in (-1,1):
        wheel(pixels,levels,depth,ray,side,True,step)
    return pixels,levels
