# M2.5 x 5 self-tapping screw, pan head dia 5.2, Phillips. z=0 = underside of the head. Head height, core dia, pitch: assumed.
# Thread is drawn as rings (looks only).
import cadquery as cq
SD,SLEN,DK,KH,SC,PI_=2.5,5.0,5.2,1.8,1.9,1.0
def screw():
    n=int((SLEN-1.0)/PI_); p=[(0,-SLEN),(.35,-SLEN),(SC/2,-SLEN+.9)]; z=-SLEN+.9
    while z+PI_<=-.05: p+=[(SC/2,z+.3),(SD/2,z+.6),(SD/2,z+.68),(SC/2,z+.98)]; z+=PI_
    p+=[(SC/2,0),(DK/2,0),(DK/2,.55)]
    s=cq.Workplane('XZ').polyline(p[:-1]).lineTo(DK/2,.55).threePointArc((DK/2*.72,KH*.82),(0,KH)).close().revolve(360,(0,0,0),(0,1,0))
    x=cq.Workplane('XY',origin=(0,0,KH+.1))
    r=x.rect(2.9,.62).extrude(-1.35,taper=12).union(x.rect(.62,2.9).extrude(-1.35,taper=12)).union(x.circle(.75).extrude(-1.35,taper=12))
    return s.cut(r)
