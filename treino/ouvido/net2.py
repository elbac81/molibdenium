from net import *
import net as N1
D2=120+4
def entra2(t): # t: dict de tramas: 0,1,3,8 -> (B,612) (L1,L2,L3)
    a=t[0];L=[jnp.max(a[:,k*NG:(k+1)*NG],1,keepdims=True) for k in range(3)]
    n=lambda q,k:jnp.clip(jnp.log10((t[q][:,k*NG:(k+1)*NG]+1e-6)/(L[k]+2e-5)),-3.5,1.)/1.5+1.2
    f=[n(0,0)[:,I5c]*g5]+[n(q,k)[:,I1c]*g1 for q,k in((0,1),(3,0),(3,1),(8,0),(0,2),(1,2),(1,1))]
    B=a.shape[0];c=lambda v:jnp.broadcast_to(v[:,:,None],(B,NP,1));pn=jnp.broadcast_to(jnp.linspace(-1,1,NP)[None,:,None],(B,NP,1))
    return jnp.concatenate(f+[pn,pn**2-.3,c(jnp.log10(L[0]+1e-6)/2+1),c(jnp.log10(L[2]+1e-6)/2+1)],2)
def ini2(k): N1.D=D2;p=N1.ini(k);N1.D=93;return p
f2=jax.jit(lambda p,t:jax.nn.sigmoid(net(p,entra2(t))))
f1=jax.jit(lambda p,t:jax.nn.sigmoid(net(p,entra(t[0][:,:408],t[3][:,:408],t[8][:,:408]))))
