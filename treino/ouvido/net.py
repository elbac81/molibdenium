# A rede: os mesmos pesos em todas as notas, por harmónicos, e depois cada nota ouve as vizinhas. Igual ao OuvidoCordas.cpp.
import numpy as np,jax,jax.numpy as jnp,optax,json,sys,time,pickle
NG=204;G0=26.;NM=38;NP=51
HM=[.5,1,2,3,4,5,6,7,8,10];OF=[-2,-1,0,1,2]
base=2*(NM-G0)+2*np.arange(NP)
def ix(ofs): return np.array([[int(round(b+24*np.log2(h)))+o for h in HM for o in ofs] for b in base])
I5=ix(OF);I1=ix([0]);bad5=(I5<0)|(I5>=NG);bad1=(I1<0)|(I1>=NG)
I5c=jnp.array(np.clip(I5,0,NG-1));I1c=jnp.array(np.clip(I1,0,NG-1));g5=jnp.array(~bad5,jnp.float32);g1=jnp.array(~bad1,jnp.float32)
NB=[-36,-28,-24,-19,-16,-12,-7,-5,-4,-3,-2,-1,1,2,3,4,5,7,12,16,19,24,28,36]
J=np.array([[p+n for n in NB] for p in range(NP)]);jb=jnp.array((J>=0)&(J<NP),jnp.float32);Jc=jnp.array(np.clip(J,0,NP-1))
def entra(a,b,c): # tramas de agora, de ha 3 e de ha 8: (B,408)
    l1=jnp.max(a[:,:NG],1,keepdims=True);l2=jnp.max(a[:,NG:],1,keepdims=True)
    n=lambda m,l:jnp.clip(jnp.log10((m+1e-6)/(l+2e-5)),-3.5,1.)/1.5+1.2
    A1=n(a[:,:NG],l1);A2=n(a[:,NG:],l2);B1=n(b[:,:NG],l1);B2=n(b[:,NG:],l2);C1=n(c[:,:NG],l1)
    f=[A1[:,I5c]*g5,A2[:,I1c]*g1,B1[:,I1c]*g1,B2[:,I1c]*g1,C1[:,I1c]*g1]
    B=a.shape[0];pn=jnp.broadcast_to(jnp.linspace(-1,1,NP)[None,:,None],(B,NP,1));lv=jnp.broadcast_to((jnp.log10(l1+1e-6)/2+1)[:,:,None],(B,NP,1))
    return jnp.concatenate(f+[pn,pn**2-.3,lv],2)
D=50+40+3
def ini(k,H=(64,32,8,40)):
    ks=jax.random.split(k,9);w=lambda k,i,o:jax.random.normal(k,(i,o))*np.sqrt(2/i)
    h1,h2,q,h3=H;return dict(a=w(ks[0],D,h1),ab=jnp.zeros(h1),b=w(ks[1],h1,h2),bb=jnp.zeros(h2),q=w(ks[2],h2,q),qb=jnp.zeros(q),c=w(ks[3],h2+q*len(NB),h3),cb=jnp.zeros(h3),d=w(ks[4],h3,2)*.1,db=jnp.array([-3.,-4.]))
def net(p,x):
    r=jax.nn.relu;h=r(x@p['a']+p['ab']);h=r(h@p['b']+p['bb']);q=r(h@p['q']+p['qb'])
    v=(q[:,Jc]*jb[...,None]).reshape(q.shape[0],NP,-1);z=r(jnp.concatenate([h,v],2)@p['c']+p['cb']);return z@p['d']+p['db']
