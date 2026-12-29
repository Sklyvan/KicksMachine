import sys,json,tempfile,numpy as np,warnings,collections
from concurrent.futures import ThreadPoolExecutor
warnings.simplefilter("ignore")
sys.path.insert(0,"./experiments/wide_rolls"); sys.path.insert(0,"./tools")
import roll,check
from kicklab.fit import engine
from pathlib import Path
first,N=int(sys.argv[1]),int(sys.argv[2])
sc=roll.read_schema(str(engine.find_render_cli()),Path(tempfile.mkdtemp())/"s.json")
def one(a):
    s,seed=a; h,b=roll.STARTS[s]
    d,l=roll.roll(s,seed,sc)
    with engine.Engine(30) as e: return s,seed,l,check.figures(e,d,h,b)
def base(s):
    h,b=roll.STARTS[s]; d=json.load(open(roll.ROOT/f"plugin/presets/{s}.json"))
    with engine.Engine(30) as e: return check.figures(e,d,h,b)
S=sys.argv[3:] or list(roll.STARTS)
with ThreadPoolExecutor(4) as ex: R=list(ex.map(one,[(s,first+i) for s in S for i in range(N)]))
for s in S:
    B=base(s); r=[x for x in R if x[0]==s]; D=np.array([x[3]["dc"] for x in r]); C=np.array([x[3]["cents"] for x in r]); P=np.array([x[3]["share"] for x in r]); L=np.array([x[3]["rms"] for x in r])
    print(f"== {s} own dc {B['dc']:.1f} cents {B['cents']:.1f} | rolls dc med {np.median(D):.1f} 90% {np.quantile(D,.9):.1f} max {D.max():.1f} over own {np.mean(D>B['dc']):.0%} over 1 {np.mean(D>1):.0%} | cents med {np.nanmedian(C):.1f} max {np.nanmax(C):.1f} >5 {np.mean(C>5):.0%} unread {np.mean(np.isnan(C)):.0%} | share min {np.nanmin(P):.2f} | rms {L.min():.1f}..{L.max():.1f} own {B['rms']:.1f}")
    for k in r[0][2]:
        g=collections.defaultdict(list)
        for x in r: g[str(x[2].get(k))].append((x[3]["dc"],x[3]["cents"]))
        print("   ",k,{o:(round(float(np.median([a for a,_ in q])),1),round(float(np.nanmedian([c for _,c in q])),1)) for o,q in sorted(g.items())})
