# Nota a nota no guitarrista 05, com as regras do SintePoli: atraso, apanhadas, a mais
from net2 import *
ln=np.load('ln.npy');B=json.load(open('B.json'));ini0=np.concatenate([[0],np.cumsum(ln)[:-1]]);val=[i for i,b in enumerate(B) if b.startswith('05')]
X=np.load('X.npy',mmap_mode='r');X3=np.load('X3.npy',mmap_mode='r');I=np.load('I.npy',mmap_mode='r')
a0=ini0[val[0]];fim=ini0[val[-1]]+ln[val[-1]]
def probs(f,p):
    F=np.concatenate([X[a0:fim],X3[a0:fim]],1);r=[]
    for s in range(8,len(F),2000):
        i=np.arange(s,min(len(F),s+2000));r.append(np.array(f(p,{q:F[i-q].astype('f4') for q in(0,1,3,8)})))
    return np.concatenate([np.zeros((8,51,2),'f4')]+r)
A=np.array(I[a0:fim]).astype(int)
def regras(P,t1=.55,tn=.5,ts=.4,tr=.6):
    soa,nov=P[...,0],P[...,1];lig=np.zeros(51,bool);des=np.full(51,99);fal=np.zeros(51,int);G=np.zeros(soa.shape,bool)
    for i in range(len(soa)):
        des+=1;e=~lig&((soa[i]>t1)|((nov[i]>tn)&(soa[i]>ts)));fal=np.where(soa[i]>.3,0,fal+1)*lig;re=lig&(nov[i]>tr)&(des>8)&(fal<4);lig&=fal<4;lig|=e;fal[e]=0;des[e|re]=0;G[i]=e|re
    return G
def mede(P,atr,**k):
    G=regras(P,**k);on=(A>0)&((np.vstack([np.zeros((1,51),int),A[:-1]])>A)|(np.vstack([np.zeros((1,51),int),A[:-1]])==0));usado=np.zeros_like(G);d=[];n=0
    for t,m in zip(*np.where(on)):
        n+=1;j=np.where(G[max(0,t-1):t+12,m])[0]
        if len(j): q=max(0,t-1)+j[0];usado[q,m]=1;d.append(A[t,m]+(q-t)*10.667+atr)
    falso=(G&~usado);perto=np.zeros_like(A,bool)
    for s in range(-3,1): perto|=np.roll(A>0,s,0)
    grave=falso&~perto;d=np.array(d);return f'apanhadas {100*len(d)/n:.1f} % | atraso {np.median(d):.0f} ms, 90 % {np.percentile(d,90):.0f} | erradas {100*grave.sum()/n:.1f}, repetidas {100*(falso&perto).sum()/n:.1f} por 100'
if __name__=='__main__':
    P=probs(f1,pickle.load(open('p.pkl','rb')));print('rede de agora',mede(P,7.4))
    for k in(dict(t1=.4),dict(t1=.4,tn=.3,ts=.2),dict(tn=.3,ts=.2)): print(k,mede(P,7.4,**k))
