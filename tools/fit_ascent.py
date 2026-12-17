"""Offline reconstruction of Apollo 11's boost profile. Requires NumPy.
Usage: python3 tools/fit_ascent.py > engine/boost.inc

Inputs are rounded event observations, not time-series telemetry. Fit a
continuous acceleration field to positions and inertial velocities by
weighted least squares. Integrate each linear segment analytically, so
the resulting Hermite table reproduces the fit without frame steps.
"""
import math, sys
import numpy as np
from math import sin, cos, sqrt, radians as rad, degrees, atan2

R=6371000.
mu=3.986004418e14
omega=7.292115e-5
north=np.array([0,sin(rad(28.6084)),-cos(rad(28.6084))])
# AS-506 Flight Evaluation Report, tables 4-1, 4-2, 4-3, 4-5.
# Range time, height, surface range, space-fixed speed, elevation of velocity.
# Heights relative to launch, spherical Earth. Intermediate motion is inferred.
observations=[
    (66.3,7800,None,None,None),(83,13600,None,None,None),
    (135.2,44000,46400,1979.0,22.957),
    (161.63,66095,93625,2764.0,19.114),
    (162.30,66700,95100,2773.9,19.020),
    (460.62,180200,1114300,5707.5,.897),
    (549,187400,1623400,6918.8,.611),
    (699.33,191084,2634000,7791.2,.015),
    (709.33,191100,2705730,7793.1,.012)
]
# Prior estimates of specific force and pitch from the acceleration and
# attitude plots, used solely to interpolate between sparse observations.
prior=np.array([
    (.3,1.068,0),(.7,1.198,0),(1.1,1.207,.04),(2.5,1.22,.41),(5,1.237,.65),
    (7.5,1.25,.34),(10,1.267,0),(13.2,1.287,0),(17,1.305,1.32),
    (20,1.33,2.35),(25,1.361,4.39),(30,1.398,6.65),
    (38,1.461,9.8),(45,1.532,12.9),(53,1.624,17.4),(60,1.71,21.8),
    (66.3,1.784,25.4),(75,1.896,30.1),(83,2.01,34.7),(92,2.126,40.4),
    (100,2.26,45.1),(110,2.454,50.6),(120,2.702,55.3),(129,2.984,59.1),
    (135.2,3.214,61.2),(135.45,2.901,61.3),(135.97,2.61,61.6),
    (140,2.742,63.2),(145,2.937,64.4),(150,3.178,65.6),(155,3.47,66.8),
    (159,3.743,67.4),(161.63,3.931,67.9),(161.7,3.937,67.93),(161.85,2.96,67.95),
    (162.09,.75,67.96),(162.3,.14,68),(162.6,.097,68.1),
    (164,.064,68.3),(164.38,.127,68.32),(165.3,.778,68.4),
    (167,.809,68.7),(172,.822,69.1),(182,.839,70.1),(192.3,.855,71.1),
    (197.9,.865,71.9),(204.1,.876,72.6),(215,.899,72.93),(230,.931,73.4),
    (250,.979,73.7),(275,1.049,74.14),(300,1.118,74.61),(325,1.204,75.38),
    (350,1.302,76.5),(375,1.416,77.33),(400,1.551,78.75),(425,1.707,79.73),
    (440,1.689,80.2),(450,1.758,80.6),
    (460.62,1.819,81.05),(460.7,1.82,81.06),(461.14,1.483,81.07),
    (462,1.466,81.1),(480,1.516,81.48),(497.7,1.596,81.8),(498.1,1.503,81.82),
    (500,1.374,81.85),(520,1.447,82.1),(535,1.513,82.3),(548.1,1.559,82.5),
    (548.22,1.493,82.5),(548.32,1.368,82.5),(548.68,.338,82.6),(549,.074,82.6),(549.66,.039,82.7),(552.2,.013,82.89),
    (553.1,.19,82.93),(554.21,.573,83.),(560,.586,83.1),(570,.59,83.33),
    (585,.603,84.7),(600,.619,85.88),(620,.63,86.9),(645,.649,87.9),
    (670,.666,88.9),(687,.679,89.5),(699.33,.686,89.7),(699.41,.686,89.72),
    (699.82,.08,89.76),(700.4,.004,89.82),(709.33,0,89.86)
])
T,G,ANGLE=prior.T
N=len(T)
H=np.zeros((N,N))
V=np.zeros_like(H)
I=np.eye(N)
for i,dt in enumerate(np.diff(T)):
    V[i+1]=V[i]+.5*dt*(I[i]+I[i+1])
    H[i+1]=H[i]+dt*V[i]+(dt**2/6)*(2*I[i]+I[i+1])

def bearing(d):
    return rad(72.058-90)+.0031+.02015*(max(0.,d/2705730.)**.79)

def position(h,d):
    a=bearing(d)
    return (R+24.5+h)*np.array([cos(a)*sin(d/R),cos(d/R),sin(a)*sin(d/R)])

def basis(h,d):
    p=position(h,d)
    up=p/np.linalg.norm(p)
    forward=(position(h,d+1.)-position(h,d-1.))*.5
    scale=np.linalg.norm(forward)
    return p,up,forward/scale,scale

def derivatives(h,d,u,v):
    p,y,x,scale=basis(h,d)
    speed=u*y+scale*v*x
    w=north*omega
    grav=-mu*p/np.linalg.norm(p)**3
    coriolis=-2*np.cross(w,speed)-np.cross(w,np.cross(w,p))
    # Remove the transport acceleration of the curvilinear coordinates.
    sec=.125
    bending=(position(h+u*sec,d+v*sec)+position(h-u*sec,d-v*sec)-2*p)/(sec*sec)
    b=grav+coriolis-bending
    return b@y,(b@x)/scale,scale

def solve(coord,h,d,u,v):
    system=[]
    rhs=[]
    def weight(row,value,sigma):
        system.append(row/sigma)
        rhs.append(value/sigma)
    prior_acc=[]
    for i,(t,g,angle) in enumerate(prior):
        ay,ax,scale=derivatives(h[i],d[i],u[i],v[i])
        drive=g*9.80665
        a=(ay+cos(rad(angle))*drive) if coord==0 else (ax+sin(rad(angle))*drive/scale)
        prior_acc.append(a)
        # Big gaps between samples should not dilute a force residual.
        width=min(1.,sqrt(6./max(1.,T[min(i+1,N-1)]-T[max(0,i-1)])))
        sigma=.53 if t<164 else .94
        if t<20:sigma=.113 if coord==0 else .044
        if t in [.3,161.7,460.7,699.41]:sigma=.043
        if 161.7<t<=162.09 or 548.32<t<549 or 699.41<t<700:sigma=.54
        if 162.3<=t<=164.38 or 549<=t<=552.2 or t>=700:sigma=.044
        if t>=553 and t<=699.33:sigma=.26
        weight(I[i],a,sigma*width)
        # Penalize sharp changes from the expected acceleration curve.
        if i:
            dt=t-T[i-1]
            diff=I[i]-I[i-1]
            da=a-prior_acc[i-1]
            weight(diff,da,sigma*(.38+dt*.012) if dt>2 else max(.09,sigma*.6))
        if i>1 and min(dt,T[i-1]-T[i-2])>2.:
            prev=T[i-1]-T[i-2]
            weight((I[i]-I[i-1])/dt-(I[i-1]-I[i-2])/prev,0.,.018 if t<162 else .004)
    for time,altitude,distance,eci,angle in observations:
        k=np.where(T==time)[0][0]
        # Ease from the pad datum to the reported geocentric insertion
        # radius (table 10-2) over the track. Keep the two velocities
        # independent of the change in reporting datum.
        altitude+=928.*min(1.,(distance or 0.)/2634000.)**2
        if coord==0:
            weight(H[k],altitude,8 if time<161.63 else 2.8)
            if eci:weight(V[k],eci*sin(rad(angle)),.047 if time>699 else .127)
        elif distance is not None:
            p,y,x,scale=basis(altitude,distance)
            tangential=eci*cos(rad(angle))
            ew=np.cross(north*omega,p)
            vz=ew@np.cross(y,x)
            speed=(sqrt(tangential**2-vz**2)-ew@x)/scale
            weight(H[k],distance,12 if time<549 else 5)
            weight(V[k],speed,.21 if time<549 else .18)
    if coord==0:
        for time,alt,err in [(1.1,.54,.082),(5,22.6,.81),(10,104.7,2.),(20,474.,12.),
                             (197.9,94755,900.),(300,144800,1600.),(375,166440,2100.)]:
            weight(H[np.where(T==time)[0][0]],alt,err)
    else:
        for time,distance,err in [(5,.28,.11),(10,1.15,.25),(13.2,1.8,.28),(30,62,7)]:
            weight(H[np.where(T==time)[0][0]],distance,err)
    return np.linalg.lstsq(np.array(system),np.array(rhs),rcond=None)[0]

h,d,u,v=np.zeros((4,N))
for _ in range(7):
    ah=solve(0,h,d,u,v)
    ad=solve(1,h,d,u,v)
    h,d,u,v=H@ah,H@ad,V@ah,V@ad

print("// Generated by tools/fit_ascent.py. Seconds, m, m, m/s, m/s, degrees, g.")
for i,(t,g,angle) in enumerate(prior):
    ay,ax,scale=derivatives(h[i],d[i],u[i],v[i])
    p,y,x,scale=basis(h[i],d[i])
    vi=u[i]*y+v[i]*scale*x+np.cross(north*omega,p)
    actual=math.hypot(ah[i]-ay,(ad[i]-ax)*scale)/9.80665
    pitch=degrees(atan2((ad[i]-ax)*scale,ah[i]-ay))
    print(f'{t:8.2f} {h[i]:10.2f} {d[i]:10.2f} {np.linalg.norm(vi):9.3f} {u[i]:8.2f} {v[i]:8.2f} {actual:6.3f} {g:6.3f} {pitch:6.2f} {angle:6.2f}',file=sys.stderr)
    # Blend from measured roll/tower avoidance to an estimate of the
    # thrust axis from the acceleration. Exclude cutoff transients.
    kt=min(1.,max(0.,(t-13.2)/25.))
    if 161<t<230:kt=max(0.,(t-170.)/60.)
    if 430<t<480:kt=min(1.,max(0.,abs(t-460.)/27.))
    if 536<t<575:kt=max(0.,min(1.,(t-554.)/21.))
    if t>681:kt=max(0.,(695.-t)/14.)
    attitude=angle+min(kt,1.)*(pitch-angle)*.82
    print(f'    {{{t:g}, {h[i]:.7f}, {d[i]:.7f}, {u[i]:.7f}, {v[i]:.7f}, {attitude:.5f}, {actual:.6f}}},')

