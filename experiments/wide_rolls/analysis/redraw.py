import sys,json,tempfile,warnings,pickle,numpy as np
from concurrent.futures import ThreadPoolExecutor
warnings.simplefilter("ignore")
sys.path[:0]=["./experiments/wide_rolls","./tools"]
import roll,check,variety
from kicklab.fit import engine
from pathlib import Path
OUT=Path(__file__).parent; N=int(sys.argv[1]); FIRST=2000000
sc=roll.read_schema(str(engine.find_render_cli()),Path(tempfile.mkdtemp())/"s.json")
def notes_dc(e,v,b,notes=check.NOTES):
    xs=e.render([v]*len(notes),extra=[{"note":n,"quality":"live","seconds":v["voice.length"],"bpm":b} for n in notes])
    return np.array([engine.dc_after_100ms(x)/(engine.DC_LIMIT*max(1.,abs(x).max())) for x in xs])
def one(a):
    s,seed=a; h,b=roll.STARTS[s]
    if seed is None: d,l=json.load(open(roll.ROOT/f"plugin/presets/{s}.json")),{}
    else: d,l=roll.roll(s,seed,sc)
    with engine.Engine(h,b) as e:
        f=check.figures(e,d,h,b); dc=notes_dc(e,d["params"],b); home=np.asarray(e.render([d["params"]])[0],float)
    return dict(s=s,seed=seed,log=l,f=f,dc=dc,b=variety.bands(home),p=d["params"])
if __name__=="__main__":
    jobs=[(s,None) for s in roll.STARTS]+[(s,FIRST+i) for s in roll.STARTS for i in range(N)]
    with ThreadPoolExecutor(4) as ex: R=list(ex.map(one,jobs))
    pickle.dump(R,open(OUT/"redraw.pkl","wb")); print(len(R))
