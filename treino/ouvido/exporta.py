# Passa os pesos treinados (p.pkl) para o Source/OuvidoPesos.h, em inteiros de 16 bits. Uso: python exporta.py p.pkl
import pickle,numpy as np,sys
p=pickle.load(open(sys.argv[1],'rb'));o=[]
for n in('a','ab','b','bb','q','qb','c','cb','d','db'):
    v=p[n];v=v.T if v.ndim==2 else v   # por saida: os pesos de cada saida seguidos
    e=float(np.abs(v).max())/32767;q=np.round(v.ravel()/e).astype(int);o.append(f'    // {n} {p[n].shape}\n    static const float {n}Escala = {e:.9e}f;\n    static const short {n}[{len(q)}] {{'+', '.join(map(str,q))+'};\n')
import textwrap
t=''.join('\n'.join(textwrap.wrap(l,150,break_long_words=False,break_on_hyphens=False)) + '\n' if len(l)>150 else l+'\n' for l in ''.join(o).split('\n') if l)
open(__import__('os').path.join(__import__('os').path.dirname(__import__('os').path.abspath(__file__)),'../../Source/OuvidoPesos.h'),'w').write('''#pragma once

// Os pesos da rede do OuvidoCordas.h (v1.26), treinada por nós (treino/ouvido) com o GuitarSet, de Q. Xi, R. Bittner, J. Pauwels, X. Ye e J. P.
// Bello (ISMIR 2018), licença CC BY 4.0: https://zenodo.org/records/3371780. Feito pelo exporta.py: não editar à mão.
namespace synth::pesos
{
'''+t+'}\n');print(sum(v.size for v in p.values()),'pesos')
