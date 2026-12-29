import pickle,itertools
from redraw import *
R=pickle.load(open(OUT/"redraw.pkl","rb")); own={x["s"]:x for x in R if x["seed"] is None}
def mv(a,b): return abs((a-a.mean(0))-(b-b.mean(0))).mean()
C={"crunch -6":lambda p:{"shpC.outGain":max(-24,p["shpC.outGain"]-6)},"square":lambda p:{"tail.waveform":"square"},"square, crunch -6":lambda p:{"tail.waveform":"square","shpC.outGain":max(-24,p["shpC.outGain"]-6)}}
def job(x):
    s=x["s"]; h,b=roll.STARTS[s]; o={}
    with engine.Engine(h,b) as e:
        for k,f in C.items():
            q={**x["p"],**f(x["p"])}; g=check.figures(e,{"params":q},h,b); o[k]=(g["dc"],np.nan_to_num(g["cents"]),variety.bands(np.asarray(e.render([q])[0],float)))
    return s,o
S=("zaag_02","zaag_03"); P=[x for s in S for x in [r for r in R if r["s"]==s and r["seed"] is not None][:100]]
with ThreadPoolExecutor(4) as ex: O=list(ex.map(job,P))
for s in S:
    L=max(1,own[s]["dc"].max())
    for k in C:
        q=[o[k] for t,o in O if t==s]; ok=[a for a in q if a[0]<=L and a[1]<=5]; g=[a for a in q if a[0]<=1 and a[1]<=5]
        d=lambda v:np.array([mv(a[2],b[2]) for a,b in itertools.combinations(v,2)] or [0])
        a,b=d(q),d(ok); print(f"{s} {k:18s} inside own+tail {len(ok)}/100, general {len(g)} | spread all {np.median(a):.1f}, inside {np.median(b):.1f}, closest {b.min():.1f}, close pairs {np.mean(b<2.7):.0%} | from start {np.median([mv(v[2],own[s]['b']) for v in ok] or [0]):.1f}")
