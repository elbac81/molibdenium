# O treino (JAX, só CPU; 9 minutos em 4 núcleos). O guitarrista 05 fica de fora, para medir. Uso: python train.py <segundos> <passos>
from net import *
X=np.load('X.npy',mmap_mode=None);Y=np.load('Y.npy');O=np.load('O.npy');ln=np.load('ln.npy');B=json.load(open('B.json'))
ini0=np.concatenate([[0],np.cumsum(ln)[:-1]]);val=np.array([b.startswith('05') for b in B])
it=np.concatenate([np.arange(a+8,a+n) for a,n,v in zip(ini0,ln,val) if not v]);iv=np.concatenate([np.arange(a+8,a+n) for a,n,v in zip(ini0,ln,val) if v])
nn=Y[it].sum(1);w=np.where(nn>=3,2.5,np.where(nn==0,.5,1.));w=np.cumsum(w/w.sum());rng=np.random.default_rng(0)
def lote(i): return X[i].astype('f4'),X[i-3].astype('f4'),X[i-8].astype('f4'),Y[i].astype('f4'),O[i].astype('f4')
def perda(p,a,b,c,y,o):
    z=net(p,entra(a,b,c));bce=lambda l,t,pw:jnp.mean(pw*t*jax.nn.softplus(-l)+(1-t)*jax.nn.softplus(l));return bce(z[...,0],y,1.6)+.5*bce(z[...,1],o,3.)
T=float(sys.argv[1]);p=ini(jax.random.PRNGKey(1));N=int(sys.argv[2]);sch=optax.cosine_onecycle_schedule(N,4e-3,.1);op=optax.adamw(sch,weight_decay=1e-4);s=op.init(p)
@jax.jit
def passo(p,s,*l): L,g=jax.value_and_grad(perda)(p,*l);u,s=op.update(g,s,p);return optax.apply_updates(p,u),s,L
f=jax.jit(lambda p,a,b,c:jax.nn.sigmoid(net(p,entra(a,b,c))))
def aval(p,m=40000):
    i=iv[::max(1,len(iv)//m)];P=np.concatenate([np.array(f(p,*lote(q)[:3])) for q in np.array_split(i,len(i)//2000)])[...,0];y=Y[i]>0;r=[]
    for t in(.3,.4,.5,.6):
        q=P>t;tp=(q&y).sum();r.append(f'{t}: P {tp/q.sum():.3f} R {tp/y.sum():.3f} F {2*tp/(q.sum()+y.sum()):.3f}')
    m=y.sum(1)>=3;q=P[m]>.4;yy=y[m];tp=(q&yy).sum();return ' | '.join(r)+f' || acordes P {tp/q.sum():.3f} R {tp/yy.sum():.3f}'
t0=time.time();e=0
for n in range(N):
    i=it[np.searchsorted(w,rng.random(256))];p,s,L=passo(p,s,*lote(i));e=float(L) if n==0 else .99*e+.01*float(L) if n%10==0 else e
    if n%2000==1999: print(n+1,round(e,4),f'{time.time()-t0:.0f}s',aval(p,15000),flush=True)
    if time.time()-t0>T: break
print('fim',n+1,aval(p));pickle.dump(jax.tree_util.tree_map(np.array,p),open('p.pkl','wb'))
