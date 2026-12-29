import sys,itertools,tempfile,numpy as np
sys.path[:0]=["./experiments/wide_rolls","./tools"]
import roll; from meas import feats,dist; from kicklab.fit import engine; from pathlib import Path
sc=roll.read_schema(str(engine.find_render_cli()),Path(tempfile.mkdtemp())/"s.json")
for s,(h,b) in roll.STARTS.items():
    docs=[roll.roll(s,1000000+i,sc)[0]["params"] for i in range(24)]
    import json; docs.append(json.load(open(roll.ROOT/f"plugin/presets/{s}.json"))["params"])
    with engine.Engine(h,b) as e: X=[feats(np.asarray(x,float)) for x in e.render(docs)]
    d=np.array([dist(X[i],X[j])["move"] for i,j in itertools.combinations(range(24),2)]); o=np.array([dist(x,X[-1])["move"] for x in X[:-1]])
    print(s,"pairs min %.1f 5%% %.1f med %.1f, under 2.7: %.0f%% | from start min %.1f med %.1f"%(d.min(),np.quantile(d,.05),np.median(d),100*np.mean(d<2.7),o.min(),np.median(o)))
