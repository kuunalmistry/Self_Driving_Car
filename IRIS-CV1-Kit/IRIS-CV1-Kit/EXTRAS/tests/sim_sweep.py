"""Robustness sweep: the same scenarios across 3 camera views x 3 car speeds, lane widths and slot sizes.
    python tests/sim_sweep.py
Reality will differ from any one setup, so this checks the autopilot is not tuned to just one."""
import sys, os, math, itertools
sys.path.insert(0, os.path.dirname(__file__)); sys.argv = ["x"]
import sim_autopilot as S
cams = {"steep":(170,650,125,420), "wide":(150,900,150,600), "flat":(220,1100,170,700)}
speeds = {"slow":160.0, "normal":260.0, "fast":360.0}
tot=ok_n=0; fails=[]
for (cn,cam),(sn,v) in itertools.product(cams.items(), speeds.items()):
    S.CAM_NEAR,S.CAM_FAR,S.HALF_NEAR,S.HALF_FAR = cam; S.V_MAX=v
    for hg in (150,220):
        wd,c=S.lane_world(S.curve,hg); ok,name,log=S.run(wd,S.Car(2600,3700,0),"lane",22,"",S.in_lane_check(c,hg),min_travel=1500)
        tot+=1; ok_n+=ok
        if not ok: fails.append(f"lane hg={hg} {cn}/{sn}: {name}")
    wd,c=S.lane_world(S.straight,190); wd.box(2090,2200,40)
    ok,name,log=S.run(wd,S.Car(2000,3700,0),"lane",22,"",S.in_lane_check(c,190))
    ok = ok and log[-1][1] < 2200-350
    tot+=1; ok_n+=ok
    if not ok: fails.append(f"obstacle {cn}/{sn}: {name} final y={log[-1][1]:.0f} {log[-1][3]}")
    for open_mm in (260,420):
        wd=S.World(); x0,hg,depth=2000,190,320; sy0=2100; sy1=sy0-open_mm; sx=x0+hg
        wd.line([(x0-hg,3900),(x0-hg,600)]); wd.line([(sx,3900),(sx,sy0)]); wd.line([(sx,sy1),(sx,600)])
        wd.line([(sx,sy0),(sx+depth,sy0)]); wd.line([(sx,sy1),(sx+depth,sy1)]); wd.line([(sx+depth,sy0),(sx+depth,sy1)])
        car=S.Car(2000,3700,0); ok,name,log=S.run(wd,car,"park",45,"")
        cx,cy=sx+depth/2,(sy0+sy1)/2
        good = log[-1][3]=="parked" and abs(car.x-cx)<depth/2 and abs(car.y-cy)<open_mm/2-40 and abs(math.degrees(car.th)-90)<15
        tot+=1; ok_n+=good
        if not good: fails.append(f"park open={open_mm} {cn}/{sn}: {log[-1][3]} off=({car.x-cx:+.0f},{car.y-cy:+.0f}) th={math.degrees(car.th):.0f}")
print(f"{ok_n}/{tot} passed"); print("\n".join(fails))
