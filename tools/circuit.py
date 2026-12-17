import sympy as sp, numpy as np
s=sp.symbols('s')
def solve(nodes, elems, fixed, opamps=(), out=None):
    """Nodal analysis. elems: list of (n1,n2,Z). fixed: dict node->expr (sources / opamp outputs as unknowns handled).
    opamps: list of (vplus, vminus, vout): vout unknown, constraint vplus=vminus, KCL at vout dropped."""
    V={n:sp.Symbol('V_'+n) for n in nodes}
    for k,v in fixed.items(): V[k]=v
    unknown=[V[n] for n in nodes if n not in fixed]
    outs={o for (_,_,o) in opamps}
    eqs=[]
    for n in nodes:
        if n in fixed or n in outs: continue
        eqs.append(sum((V[n]-V[b])/Z for (a,b,Z) in elems if a==n)+sum((V[n]-V[a])/Z for (a,b,Z) in elems if b==n))
    for (p,m,o) in opamps: eqs.append(V[p]-V[m])
    sol=sp.solve(eqs,unknown,dict=True)[0]
    return sp.simplify(sol[V[out]] if out in nodes and out not in fixed else V[out].subs(sol))
R=lambda x: sp.nsimplify(x)
C=lambda x: 1/(s*sp.nsimplify(x))
k=1e3; n=1e-9; p=1e-12; u=1e-6
Vi=sp.Symbol('Vi')
def tf(expr):
    H=sp.simplify(expr/Vi); num,den=sp.fraction(sp.together(H))
    num=sp.Poly(sp.expand(num),s); den=sp.Poly(sp.expand(den),s)
    nc=[float(c) for c in num.all_coeffs()]; dc=[float(c) for c in den.all_coeffs()]
    return np.array(nc)/dc[0], np.array(dc)/dc[0]

def prefilter(growl, bite_short_r8, bite_on):
    Cin = 22*n + (68*n if growl else 0)
    el=[('in','N1',C(Cin)),('N1','N2',R(220*k)),('N1','N3',R(2.2*k)),('N2','N4',C(1*n)),
        ('N3','N4',R(47*k)),('N4','N5',R(100*k)),('VO','N5',R(2.2*k)),('N3','N5',C(10*n)),('N2','VO',R(220*k))]
    if bite_on:
        if bite_short_r8: el.append(('N4','N3',R(1)))   # pin2-pin3
        else: el.append(('N4','N5',R(100*k)))           # pin2-pin1 via R5
    nodes=['in','N1','N2','N3','N4','N5','VO','g']
    return tf(solve(nodes,el,{'in':Vi,'g':0},[('g','N2','VO')],'VO'))

def upper():
    el=[('in','Na',R(8.2*k)),('Na','g',C(22*n)),('Na','Nb',R(150*k)),('in','Nb',C(2.2*n)),('Nb','Nc',R(10*k)),
        ('Nc','Vd',C(1*n)),('Nc','Ne',R(10*k)),('Ne','g',C(1*n)),('Vd','Nf',R(10*k)),('Nf','Vg',C(1*n)),('Nf','Nh',R(47*k)),('Nh','g',C(1*n))]
    nodes=['in','g','Na','Nb','Nc','Vd','Ne','Nf','Vg','Nh']
    return tf(solve(nodes,el,{'in':Vi,'g':0},[('Ne','Vd','Vd'),('Nh','Vg','Vg')],'Vg'))

def lower(r51_closed=False):
    el=[('in','Ma',R(47*k)),('Ma','g',C(22*n)),('Ma','Mb',R(47*k)),('in','Mb',C(2.2*n)),('Mb','Mc',R(10*k)),
        ('Mc','Md',C(1*n)),('Mc','Me',R(47*k)),('Me','g',C(1*n)),('Md','Mf',R(22*k)),('Mf','Mg',C(2.2*n)),('Mf','Mh',R(47*k)),('Mh','g',C(1*n)),
        ('Mg','P',R(10*k)),('L','X',C(6.8*n)),('X','Y',R(10*k)),('Y','Z',C(120*n)),('Y','g',R(10*k)),
        ('Nm','L',R(10*k)),('Nm','O7',R(20*k))]
    if r51_closed: el.append(('P','L',R(1e-3)))
    nodes=['in','g','Ma','Mb','Mc','Md','Me','Mf','Mg','Mh','P','L','X','Y','Z','Nm','O7']
    return tf(solve(nodes,el,{'in':Vi,'g':0},[('Me','Md','Md'),('Mh','Mg','Mg'),('X','Z','Z'),('P','Nm','O7')],'O7'))

def post():
    el=[('in','M',R(56*k)),('M','G',C(270*p)),('G','H',R(10*k)),('H','Z',C(270*n)),('H','g',R(10*k))]
    nodes=['in','g','M','G','H','Z']
    return tf(solve(nodes,el,{'in':Vi,'g':0},[('G','Z','Z')],'M'))

if __name__=='__main__':
    import json,sys
    f=np.array([30,60,100,200,400,800,1500,2800,5000,8000,12000,16000])
    def mag(b,a): w=2j*np.pi*f; return np.round(20*np.log10(np.abs(np.polyval(b,w)/np.polyval(a,w))),1)
    res={}
    for g in (0,1):
        for mode in ('off','shortR8','R5'):
            b,a=prefilter(g, mode=='shortR8', mode!='off'); res[f'pre_g{g}_{mode}']=(b,a)
            print('pre growl',g,mode,mag(b,a))
    b,a=upper(); res['upper']=(b,a); print('upper',mag(b,a))
    for r in (False,True):
        b,a=lower(r); res[f'lower_r51{int(r)}']=(b,a); print('lower r51',r,mag(b,a))
    b,a=post(); res['post']=(b,a); print('post',mag(b,a))
    print('freqs',f)
    json.dump({k:[list(v[0]),list(v[1])] for k,v in res.items()},open('./tfs.json','w'))
