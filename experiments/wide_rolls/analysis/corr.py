import pickle,time
from redraw import *
R=pickle.load(open(OUT/"redraw.pkl","rb")); own={x["s"]:x for x in R if x["seed"] is None}
def mv(a,b): return abs((a-a.mean(0))-(b-b.mean(0))).mean()
def job(x):
    s=x["s"]; h,b=roll.STARTS[s]; p=x["p"]; res={}
    with engine.Engine(h,b) as e:
        def t(name,**c):
            q={**p,**{k.replace("__","."):v for k,v in c.items()}}; d=notes_dc(e,q,b).max(); res.setdefault(name,[]).append((d,q))
        t("as rolled")
        for d in(-3,-6,-12): t(f"crunch {d} dB",shpC__outGain=max(-24,p["shpC.outGain"]+d))
        t("bus clip off",busClip__enabled=False); t("bus drive 0",busClip__drive=0)
        t("flanger off",flanger__enabled=False)
        t("square crunch",tail__waveform="square")
        for i in range(4):
            for j in range(6): t("best of 24 phases",tail__startPhase=round((p["tail.startPhase"]+i/4)%1,3),rumble__startPhase=round((p["rumble.startPhase"]+j/6)%1,3))
        out={}
        for k,v in res.items():
            d,q=min(v,key=lambda a:a[0]); y=np.asarray(e.render([q])[0],float); out[k]=(d,mv(variety.bands(y),x["b"]))
    return s,out
P=[x for s in ("zaag_02","zaag_03","uptempo_04") for x in [r for r in R if r["s"]==s and r["seed"] is not None][:12]]
with ThreadPoolExecutor(4) as ex: O=list(ex.map(job,P))
for s in ("zaag_02","zaag_03","uptempo_04"):
    print(s,"own",round(own[s]["dc"].max(),1))
    for k in O[0][1]: 
        d=np.array([o[k][0] for q,o in O if q==s]); m=np.array([o[k][1] for q,o in O if q==s]); print("   %-18s median %.1f max %.1f inside own %d/12, moves the sound %.1f dB"%(k,np.median(d),d.max(),(d<=max(1,own[s]["dc"].max())).sum(),np.median(m)))
h,b=roll.STARTS["zaag_02"]; v=P[0]["p"]
with engine.Engine(h,b) as e:
    t0=time.time(); notes_dc(e,v,b,(30,)*1); a=time.time()-t0; t0=time.time(); notes_dc(e,v,b,(30,)*41); print("live render per note, ms",1000*(time.time()-t0-a)/40)
