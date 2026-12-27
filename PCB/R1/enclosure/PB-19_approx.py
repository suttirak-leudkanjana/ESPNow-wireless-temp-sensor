# PB-19 box. Base plate: updated measured drawing from the user (2026-12-26, rev 2). Cover: measured
# drawing from the user (2026-12-26). Posts are centred (the drawing gives 6.8 from the left edge, symmetric would be 6.95).
# x = long side, z=0 = underside of the plate. PCB centre = box centre.
import cadquery as cq
L,W,LF=84.9,56.4,110.1                           # body, body, over the flanges
FZ,LZ,LIP,FL,BOS,PIN=3.2,4.2,6.2,2.3,5.5,7.3     # green, blue, yellow, centre, white, pink heights
OX,OY,IX,IY=80.8,51.8,77.75,48.8                 # yellow lip outside / inside
HX,HY,HD,HP=56.1/2,36.5/2,4.5,2.2                # pink: PCB standoffs = H1-H4
PX,PY,PD,PH=71.0/2,42.0/2,6.0,3.5                # white: cover screw bosses
EX,EY,ED=98.0/2,38.2/2,5.0; SW,SL=2.5,11.4       # wall-mount holes and slots
R=1.0
HW,PO,TOP=35.2,32.0,2.2; H=LZ+HW; CP=6.0; PIL=3.5  # cover: wall, posts, top plate, post and hole dia
XY=[(a,b) for a in(-1,1) for b in(-1,1)]
def rr(l,w,h,r,z): return cq.Workplane('XY',origin=(0,0,z)).rect(l,w).extrude(h).edges('|Z').fillet(r)
def cyl(pts,d,h,z): return cq.Workplane('XY',origin=(0,0,z)).pushPoints(pts).circle(d/2).extrude(h)
posts=[(a*PX,b*PY) for a,b in XY]; holes=[(a*HX,b*HY) for a,b in XY]; ears=[(a*EX,b*EY) for a,b in XY]
P=[(LF/2,PY),(L/2,W/2),(-L/2,W/2),(-LF/2,PY),(-LF/2,-PY),(-L/2,-W/2),(L/2,-W/2),(LF/2,-PY)]
base=cq.Workplane('XY').polyline(P).close().extrude(FZ).edges('|Z').fillet(R)
base=base.union(rr(L,W,LZ-1,R,1)).union(rr(OX,OY,LIP-1,R,1)).cut(rr(IX,IY,9,R,FL))   # centre is a pocket
base=base.union(cyl(posts,PD,BOS-1,1)).cut(cyl(posts,PH,20,-1))
base=base.union(cyl(holes,HD,PIN-1,1)).cut(cyl(holes,HP,20,1.2))      # pilot stops 1.2 above the underside (assumed)
base=base.cut(cyl(ears,ED,20,-1)).cut(cq.Workplane('XY',origin=(0,0,-1)).pushPoints([(-EX,0),(EX,0)]).slot2D(SL,SW,90).extrude(20))
# cover, heights measured from its outer top face: wall 35.2, screw posts 32, top plate 2.2. The wall rests on the blue step (LZ)
CIX,CIY,CR=80.8,51.8,1.0                         # inside of the wall: 2.05 / 2.3 thick
cover=rr(L,W,HW,CR,LZ).cut(rr(CIX,CIY,HW-TOP,CR,LZ))
cover=cover.union(cyl(posts,CP,PO-TOP+.5,H-PO)).cut(cyl(posts,PIL,PO-TOP,H-PO))
cover_plain=cover
# J1-J5 opening in one long wall (y<0): one slot, open at the rim so the cover drops over the headers
SX,SH,SR=50.0,13.0,1.0                           # width, height from the rim, corner radius
slot=cq.Workplane('XY').box(SX,6,SH+5,centered=(True,True,False)).edges('|Y and >Z').fillet(SR).translate((0,-W/2,LZ-5))
cover=cover.cut(slot)
BZ=PIN                                           # underside of the PCB
