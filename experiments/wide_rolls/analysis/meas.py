import sys,itertools,numpy as np,soundfile as sf
O="renders/heard/"
def load(n):
    x,sr=sf.read(O+n+".wav"); x=x if x.ndim==1 else x.mean(1); assert sr==48000; return x
def spec(x,win=1024,hop=480,nfft=4096,T=.4):
    x=np.concatenate([np.zeros(win//2),x[:int(T*48000)],np.zeros(max(0,int(T*48000)-len(x))+win)]); n=int(T*48000)//hop
    w=np.hanning(win); X=np.array([abs(np.fft.rfft(w*x[i*hop:i*hop+win],nfft))**2 for i in range(n)]); return X
f=np.fft.rfftfreq(4096,1/48000)
def bank(edges): return np.array([((f>=a)&(f<b)).astype(float) for a,b in zip(edges[:-1],edges[1:])])
HALF=bank(40*2**(np.arange(0,18.1)/2)); COARSE=bank([20,90,400,2500,16000])
def db(P,deep): d=10*np.log10(P+1e-12); return np.maximum(d,d.max()-deep)-d.max()
def feats(x):
    X=spec(x); H=X@HALF.T; C=X@COARSE.T
    s=(H/H.sum(1).max())**.3
    return dict(halfdb=db(H,45),coarsedb=db(C,40),sone=s,sonecoarse=(C/C.sum(1).max())**.3,env=((X.sum(1)/X.sum(1).max())**.3)[:,None],
      highenv=((C[:,2:].sum(1)/C[:,2:].sum(1).max())**.3)[:,None],shape=(H/H.sum(1,keepdims=True).clip(1e-9))**.3)
def dist(a,b):
    out={}
    for k in a:
        A,B=a[k],b[k]
        if k.endswith("db"): out[k]=abs(A-B-(A-B).mean()).mean()
        else: out[k]=np.sqrt(((A-B)**2).sum()/np.sqrt((A**2).sum()*(B**2).sum()))
    # movement only: each band's envelope around its own mean
    A,B=a["halfdb"],b["halfdb"]; A=A-A.mean(0); B=B-B.mean(0); out["move"]=abs(A-B).mean()
    A,B=a["coarsedb"],b["coarsedb"]; A=A-A.mean(0); B=B-B.mean(0); out["movecoarse"]=abs(A-B).mean()
    return out
if __name__=="__main__":
    F={}
    def g(n):
        if n not in F: F[n]=feats(load(n))
        return F[n]
    P=lambda L:list(itertools.combinations(L,2))
    same=P([f"zaag_{i}" for i in range(1,5)])+P([f"gabber_{i}" for i in range(1,5)]); diff=P([f"uptempo_0{i}" for i in range(2,9)]); sim=P(["uptempo_09","uptempo_10","uptempo_11"]); st=[("zaag_01",f"zaag_{i}") for i in range(1,5)]+[("gabber_01",f"gabber_{i}") for i in range(1,5)]
    z=[("zaag_02","zaag_03")]; S=P(["zaag_01","gabber_01","euphoric_01","raw_01","frenchcore_01","uptempo_01"])
    R={k:[dist(g(a),g(b)) for a,b in v] for k,v in dict(same=same,start=st,sim=sim,diff=diff,zaag23=z,styles=S).items()}
    for m in R["same"][0]:
        v={k:np.array([d[m] for d in r]) for k,r in R.items()}; auc=np.mean(v["diff"][:,None]>v["same"][None])
        print(f"{m:11s} auc {auc:.2f} zaag {v['same'][:6].min():.3f}-{v['same'][:6].max():.3f} gabber {v['same'][6:].min():.3f}-{v['same'][6:].max():.3f} | sim {np.round(v['sim'],3)} | diff min {v['diff'].min():.3f} med {np.median(v['diff']):.3f} max {v['diff'].max():.3f} | z23 {v['zaag23'][0]:.3f} styles min {v['styles'].min():.3f} med {np.median(v['styles']):.3f} | rollvsstart max {v['start'].max():.3f}")
