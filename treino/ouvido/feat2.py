# junta ao treino a janela de 21 ms e a idade de cada nota (ms desde o ataque, 0 = calada)
import feat
from feat import *
L3=256;w3=np.hanning(L3);w3/=w3.sum()/2
def caso2(a):
    f,v=a;b=f.split('/')[-1][:-5];w=wave.open(f'mix/{b}_mix.wav');x=np.frombuffer(w.readframes(w.getnframes()),'<i2')/32768.
    rng=np.random.default_rng(abs(sum(map(ord,b))*7+v));st=0. if v==0 else rng.uniform(-5,4);q=2**(st/12)
    x=resample_poly(x,40,147)
    if v: x=resample(x,int(len(x)/q))
    x=cor(x,rng) if v else x*.5/(abs(x).max()+1e-9)
    n=len(x)//HOP;xp=np.concatenate([np.zeros(L3),x]).astype('f4');e=(np.arange(n)+1)*HOP+L3
    F=np.concatenate([grelha(abs(np.fft.rfft(xp[e[s:s+1024,None]-L3+np.arange(L3)]*w3,NF)).astype('f4')) for s in range(0,n,1024)])
    I=np.zeros((n,NP),np.uint8);T=HOP/SR
    for an in json.load(open(f))['annotations']:
        if an['namespace']!='note_midi': continue
        for d in sorted(an['data'],key=lambda d:d['time']):
            m=int(round(d['value']+st))-NM
            if not 0<=m<NP: continue
            a0=d['time']/q;a1=a0+d['duration']/q;t=np.arange(max(0,int(np.ceil(a0/T))-1),min(n,int(a1/T)))
            I[t,m]=np.clip(np.round(((t+1)*T-a0)*1000),1,250)
    return F.astype(np.float16),I
if __name__=='__main__':
    fs=sorted(glob.glob('an/*.jams'));J=[(f,v) for f in fs for v in((0,1) if not f.split('/')[-1].startswith('05') else (0,))]
    with ProcessPoolExecutor(4) as P: R=list(P.map(caso2,J,chunksize=4))
    assert [len(r[0]) for r in R]==list(np.load('ln.npy'));np.save('X3.npy',np.concatenate([r[0] for r in R]));np.save('I.npy',np.concatenate([r[1] for r in R]));print('ok')
