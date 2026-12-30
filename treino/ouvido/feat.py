# Prepara o GuitarSet para o treino: as mesmas medidas que o OuvidoCordas.cpp faz (janelas de 125 e 43 ms, só do passado), com variantes
# (altura, cor de captador, ruído, volume). Precisa das pastas an/ e mix/ (annotation.zip e audio_mono-pickup_mix.zip) na pasta de trabalho.
import numpy as np,json,glob,wave,sys
from scipy.signal import resample_poly,firwin,lfilter,butter,sosfilt,resample
from concurrent.futures import ProcessPoolExecutor
SR=12000;HOP=128;L1=1500;L2=512;NF=4096;G0=26.0;NG=204;NM=38;NP=51
k=np.arange(NF//2+1)*SR/NF;gm=G0+.5*np.arange(NG);gf=440*2**((gm-69)/12)
lo=np.searchsorted(k,gf*2**(-.25/12));hi=np.searchsorted(k,gf*2**(.25/12))
w1=np.hanning(L1);w1/=w1.sum()/2;w2=np.hanning(L2);w2/=w2.sum()/2
def grelha(M):
    out=np.empty((len(M),NG),np.float32);fr=np.clip(gf/(SR/NF),0,NF//2-1.001);i=fr.astype(int);f=(fr-i).astype(np.float32)
    out[:]=M[:,i]*(1-f)+M[:,i+1]*f
    for b in range(NG):
        a,c=lo[b],min(hi[b],NF//2+1)
        if c>a: out[:,b]=np.maximum(out[:,b],M[:,a:c].max(1))
    out[:,gf>5600]=0;return out
def espetros(x):  # x a 12k; trama t acaba na amostra (t+1)*HOP
    n=len(x)//HOP;xp=np.concatenate([np.zeros(L1),x]).astype(np.float32);A=[];
    for s in range(0,n,1024):
        t=np.arange(s,min(n,s+1024));e=(t+1)*HOP+L1
        r=[]
        for L,w in((L1,w1),(L2,w2)):
            ix=e[:,None]-L+np.arange(L);r.append(grelha(abs(np.fft.rfft(xp[ix]*w,NF)).astype(np.float32)))
        A.append(np.concatenate(r,1))
    return np.concatenate(A)
def cor(x,rng):
    # um captador elétrico inventado: pente da posição, ressonância, inclinação; ruído; volume
    if rng.random()<.6:
        d=int(rng.uniform(4,40));x=x-rng.uniform(.3,.95)*np.concatenate([np.zeros(d),x[:-d]])
    s=butter(1,rng.uniform(1500,5000),fs=SR,output='sos') if rng.random()<.5 else butter(1,rng.uniform(150,600),'high',fs=SR,output='sos')
    x=x+(rng.uniform(-.7,2) if rng.random()<.7 else 0)*sosfilt(s,x);x=x/(abs(x).max()+1e-9)
    if rng.random()<.25: g=rng.uniform(1,4);x=np.tanh(g*x)/g
    return x*10**(rng.uniform(-24,-3)/20)+rng.normal(0,10**(rng.uniform(-90,-62)/20),len(x))
def caso(a):
    f,v=a;b=f.split('/')[-1][:-5];w=wave.open(f'mix/{b}_mix.wav');sr=w.getframerate();x=np.frombuffer(w.readframes(w.getnframes()),'<i2')/32768.
    rng=np.random.default_rng(hash((b,v))&0xffff if 0 else abs(sum(map(ord,b))*7+v));st=0. if v==0 else rng.uniform(-5,4);q=2**(st/12)
    x=resample_poly(x,40,147);
    if v: x=resample(x,int(len(x)/q))
    x=cor(x,rng) if v else x*.5/(abs(x).max()+1e-9)
    F=espetros(x);n=len(F);Y=np.zeros((n,NP),np.uint8);O=np.zeros((n,NP),np.uint8);T=HOP/SR
    for an in json.load(open(f))['annotations']:
        if an['namespace']!='note_midi': continue
        for d in an['data']:
            m=int(round(d['value']+st))-NM
            if not 0<=m<NP: continue
            a0=d['time']/q;a1=a0+d['duration']/q
            # a trama t só conhece até (t+1)*T: pede-se a nota 18 ms depois do ataque
            i0=int(np.ceil((a0+.018)/T))-1;i1=int((a1)/T);Y[max(0,i0):i1,m]=1;O[max(0,i0):min(i1,i0+5),m]=1
    return F.astype(np.float16),Y,O,b
if __name__=='__main__':
    fs=sorted(glob.glob('an/*.jams'));J=[(f,v) for f in fs for v in((0,1) if not f.split('/')[-1].startswith('05') else (0,))]
    X=[];Y=[];O=[];B=[]
    with ProcessPoolExecutor(4) as P:
        for i,(a,b,c,n) in enumerate(P.map(caso,J,chunksize=4)): X.append(a);Y.append(b);O.append(c);B.append(n)
    ln=np.array([len(a) for a in X]);np.save('ln.npy',ln);np.save('X.npy',np.concatenate(X));np.save('Y.npy',np.concatenate(Y));np.save('O.npy',np.concatenate(O));json.dump(B,open('B.json','w'));print(ln.sum(),'tramas',np.concatenate(Y).sum(1).mean(),'notas/trama')
