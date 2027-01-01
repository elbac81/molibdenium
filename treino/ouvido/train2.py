# uso: train2.py <segundos> <passos> <pede ms> <saida> [peso do inicio]
from net2 import *
X=np.load('X.npy');X3=np.load('X3.npy');I=np.load('I.npy');ln=np.load('ln.npy');B=json.load(open('B.json'));OFF=int(sys.argv[3]);PW=float(sys.argv[5]) if len(sys.argv)>5 else 2.
ini0=np.concatenate([[0],np.cumsum(ln)[:-1]]);val=np.array([b.startswith('05') for b in B])
it=np.concatenate([np.arange(a+8,a+n) for a,n,v in zip(ini0,ln,val) if not v])
nn=(I[it]>0).sum(1);novo=((I[it]>0)&(I[it]<60)).any(1);w=np.where(nn>=3,2.5,np.where(nn==0,.5,1.))*np.where(novo,1.8,1.);w=np.cumsum(w/w.sum());rng=np.random.default_rng(0)
def lote(i): return {q:np.concatenate([X[i-q],X3[i-q]],1).astype('f4') for q in(0,1,3,8)},I[i].astype('f4')
def perda(p,t,i):
    z=net(p,entra2(t));y=(i>=OFF)*1.;o=((i>=OFF)&(i<OFF+48))*1.;cedo=((i>0)&(i<60))*1.;livre=1-((i>0)&(i<OFF))*1.
    bce=lambda l,t,pw,m:jnp.mean(m*(pw*t*jax.nn.softplus(-l)+(1-t)*jax.nn.softplus(l)));return bce(z[...,0],y,1.6+(PW-1)*cedo,livre)+.5*bce(z[...,1],o,3.,livre)
T=float(sys.argv[1]);p=ini2(jax.random.PRNGKey(1));K=int(sys.argv[2]);op=optax.adamw(optax.cosine_onecycle_schedule(K,4e-3,.1),weight_decay=1e-4);s=op.init(p)
@jax.jit
def passo(p,s,t,i): L,g=jax.value_and_grad(perda)(p,t,i);u,s=op.update(g,s,p);return optax.apply_updates(p,u),s,L
t0=time.time()
for n in range(K):
    i=it[np.searchsorted(w,rng.random(256))];p,s,L=passo(p,s,*lote(i))
    if n%1000==999: print(n+1,float(L),f'{time.time()-t0:.0f}s',flush=True)
    if time.time()-t0>T: print('cortado');break
pickle.dump(jax.tree_util.tree_map(np.array,p),open(sys.argv[4],'wb'))
import ev
P=ev.probs(f2,p);np.save(sys.argv[4]+'.npy',P)
for k in({},dict(t1=.45,tn=.4,ts=.3),dict(t1=.65,tn=.6,ts=.5)): print(sys.argv[4],k,ev.mede(P,3.9,**k),flush=True)
