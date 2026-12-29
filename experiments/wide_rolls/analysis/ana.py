import pickle,itertools,collections,numpy as np
from redraw import *
R=pickle.load(open(OUT/"redraw.pkl","rb"))
def mv(a,b): return abs((a-a.mean(0))-(b-b.mean(0))).mean()
def spread(q):
    d=np.array([mv(x["b"],y["b"]) for x,y in itertools.combinations(q[:60],2)]); return (np.median(d),np.quantile(d,.05),np.mean(d<2.7)) if len(d) else (0,0,0)
for s in roll.STARTS:
    own=[x for x in R if x["s"]==s and x["seed"] is None][0]; r=[x for x in R if x["s"]==s and x["seed"] is not None]
    lim=max(1.,own["dc"].max()); cl=max(5,own["f"]["cents"])
    ok=[x for x in r if x["dc"].max()<=lim]; ok2=[x for x in ok if np.nan_to_num(x["f"]["cents"])<=cl and x["f"]["share"]>.2]; g=[x for x in r if x["dc"].max()<=1]; nine=[x for x in r if x["dc"].max()<=9]
    # notes rendered until the first failure, hardest notes first
    order=np.argsort(-np.mean([x["dc"]>lim for x in r],0)); n=[next((i+1 for i,k in enumerate(order) if x["dc"][k]>lim),24) for x in r]
    print(f"== {s} limit {lim:.1f} cents {cl:.1f} | inside {len(ok)}/{len(r)}, with tail {len(ok2)}, general limit {len(g)}, <=9 {len(nine)} | notes per draw early exit {np.mean(n):.1f}")
    print("   spread all  med %.1f 5%% %.1f close %.0f%%"%tuple(np.array(spread(r))*[1,1,100]), "| inside+tail med %.1f 5%% %.1f close %.0f%%"%tuple(np.array(spread(ok2))*[1,1,100]), "| from own", round(np.median([mv(x["b"],own["b"]) for x in r]),1), round(np.median([mv(x["b"],own["b"]) for x in ok2] or [0]),1))
    for k in r[0]["log"]:
        a=collections.Counter(str(x["log"].get(k)) for x in r); b=collections.Counter(str(x["log"].get(k)) for x in ok2); print("     ",k,{o:f"{b[o]}/{a[o]}" for o in sorted(a)})
