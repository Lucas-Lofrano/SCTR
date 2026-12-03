#!/usr/bin/env python3
"""Gera secoes/08_rastreabilidade.tex a partir das fichas \req de secoes/04_requisitos.tex.
Uso (na pasta latex):  python3 scripts/gera_rastreabilidade.py
"""
import os, re, json
BASE = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
src=open(os.path.join(BASE,'secoes','04_requisitos.tex'),encoding='utf8').read()
def args(s,i,n):
    out=[]
    for _ in range(n):
        while s[i].isspace(): i+=1
        assert s[i]=='{',(s[i-20:i+20])
        d=0;j=i
        while True:
            if s[j]=='{' and s[j-1]!='\\': d+=1
            elif s[j]=='}' and s[j-1]!='\\':
                d-=1
                if d==0: break
            j+=1
        out.append(s[i+1:j]); i=j+1
    return out,i
reqs=[]
for m in re.finditer(r'\\req(?=\{)',src):
    a,_=args(src,m.end(),7)
    reqs.append(a)
prio={'\\prioM':'M','\\prioS':'S','\\prioC':'C','--':'--'}  # '--': requisito retirado
rqtxt={'RQ-01':'Medir correntes trifásicas','RQ-02':'Calcular RMS ($N \\in \\{32,64,128\\}$)','RQ-03':'Cobrir a 10ª harmônica',
'RQ-04':'Telemetria normal ($\\leq$ \\SI{100}{\\milli\\second})','RQ-05':'Telemetria de evento (\\SI{1}{\\milli\\second})','RQ-06':'Detectar mudança abrupta',
'RQ-07':'Parametrização remota com confirmação','RQ-08':'Orçamento do sistema ($\\leq$ \\Fsys)'}
out=[]
out.append(r"""% =====================================================================
% ARQUIVO GERADO a partir das fichas da Seção 4 (scripts/gera_rastreabilidade.py).
% =====================================================================
\section{Matriz de rastreabilidade}
\label{sec:rastreabilidade}
% =====================================================================
A Tabela~\ref{tab:rastr-prof} liga cada requisito do professor aos requisitos deste
documento e aos ensaios. A Tabela~\ref{tab:rastr-completa} lista todos os requisitos com
origem, prioridade, método e ensaio. Todos os requisitos do professor têm ao menos um
requisito e um ensaio associados; todos os ensaios VT-01 a VT-12 verificam ao menos um
requisito, exceto VT-10, retirado.

\begin{table}[H]
\centering
\caption{Requisito do professor $\rightarrow$ requisitos do documento $\rightarrow$ verificação.}
\label{tab:rastr-prof}
\small
\begin{tabularx}{\linewidth}{@{}l L{3.4cm} X L{2.6cm}@{}}
\toprule
\textbf{RQ} & \textbf{Requisito do professor} & \textbf{Requisitos do documento} & \textbf{Ensaios}\\
\midrule""")
def vts(r): return sorted(set(re.findall(r'VT-\d\d',r[6])))
for rq,t in rqtxt.items():
    ids=[r[0] for r in reqs if re.search(rq+r'(?!\d)',r[3])]
    v=sorted(set(sum([vts(r) for r in reqs if r[0] in ids],[])))
    out.append(f"{rq} & {t} & {', '.join('\\rref{'+i+'}' for i in ids)} & {', '.join(v)}\\\\")
    assert ids and v, rq
out.append(r"""\bottomrule
\end{tabularx}
\end{table}

{\small
\begin{longtable}{@{}l L{5.6cm} c L{2.2cm} L{3.2cm}@{}}
\caption{Matriz completa: requisito, origem, prioridade, método e ensaio.}\label{tab:rastr-completa}\\
\toprule
\textbf{ID} & \textbf{Origem} & \textbf{Prio.} & \textbf{Método} & \textbf{Ensaio}\\
\midrule
\endfirsthead
\toprule
\textbf{ID} & \textbf{Origem} & \textbf{Prio.} & \textbf{Método} & \textbf{Ensaio}\\
\midrule
\endhead
\bottomrule
\endfoot""")
allv=set()
for r in reqs:
    m=r[6].split('--')[0].strip().rstrip('.')
    m=re.sub(r'\s+',' ',m) or '--'
    v=vts(r); allv|=set(v)
    extra=' + teste unitário' if 'unitário' in r[6] else ''
    out.append(f"\\rref{{{r[0]}}} & {re.sub(chr(10),' ',r[3])} & {prio[r[4].strip()]} & {m} & {', '.join(v) if v else '--'}{extra}\\\\")
out.append(r"""\end{longtable}
}""")
missing=[f"VT-{i:02d}" for i in range(1,13) if i!=10 and f"VT-{i:02d}" not in allv]
assert not missing, missing
open(os.path.join(BASE,'secoes','08_rastreabilidade.tex'),'w',encoding='utf8').write('\n'.join(out)+'\n')
from collections import Counter
print(Counter(prio[r[4].strip()] for r in reqs), 'ok')
