"""Makes src/c/handwriting.c and .h from the two handwriting sets (needs numpy).

Usage: python3 make_handwriting.py pendigits-orig.tes ujipenchars2.txt src/c

pendigits-orig.tes.Z (unpack it with gzip -d) and ujipenchars2.txt come from
https://archive.ics.uci.edu/dataset/81 and https://archive.ics.uci.edu/dataset/177
"""
import collections, math, re, sys
import numpy as np

DIGITS_FILE, LETTERS_FILE, out = sys.argv[1:]

def load(fn):
    out=[];cur=None
    for l in open(fn,errors='replace'):
        t=l.split()
        if not t: continue
        if t[0]=='.SEGMENT': cur=dict(lab=t[-1].strip('"'),com=None,st=[]);out.append(cur)
        elif t[0]=='.COMMENT' and cur is not None and cur['com'] is None: cur['com']=t[1:]
        elif t[0]=='.PEN_DOWN' and cur: cur['st'].append([])
        elif cur and cur['st'] and re.match(r'-?\d+$',t[0]) and len(t)==2: cur['st'][-1].append((int(t[0]),int(t[1])))
    return out
def norm(st):
    X=[p[0]for t in st for p in t];Y=[p[1]for t in st for p in t]
    x0,y0=min(X),min(Y);w,h=max(X)-x0,max(Y)-y0
    k=min(100/max(h,1),110/max(w,1));dy=(100-h*k)/2;o=[]
    for t in st:
        r=[]
        for a,b in t:
            q=(round((a-x0)*k),round((b-y0)*k+dy))
            if not r or r[-1]!=q:r.append(q)
        o.append(r)
    return o
def rs(st,n=24):
    p=[(q[0]-0,q[1])for t in st for q in t];d=[0]
    for a,b in zip(p,p[1:]):d.append(d[-1]+math.dist(a,b))
    o=[];j=0
    for i in range(n):
        s=d[-1]*i/(n-1)
        while j<len(p)-2 and d[j+1]<s:j+=1
        if len(p)<2:o.append(p[0]);continue
        g=d[j+1]-d[j];f=(s-d[j])/g if g else 0
        o.append((p[j][0]+f*(p[j+1][0]-p[j][0]),p[j][1]+f*(p[j+1][1]-p[j][1])))
    return o

# Writer 36: the test file's writers are numbered after the 30 in the training file
P36=[]
for d in range(10):
    V=[norm([[(a,-b)for a,b in t]for t in x['st'] if t])for x in load(DIGITS_FILE) if x['com'][1]=='6' and x['lab']==str(d)]
    R=[rs(s)for s in V]
    sc=[sorted(sum(math.dist(a,b)for a,b in zip(r,q))for q in R)[len(R)//2]for r in R]
    P36.append([[[c for q in t for c in q]for t in V[i]]for i in sorted(range(len(V)),key=lambda i:sc[i])])  # most typical first

names=[];L=collections.defaultdict(lambda:collections.defaultdict(list));cur=None
for l in open(LETTERS_FILE,encoding='latin-1'):
    t=l.split()
    if not t:continue
    if t[0]=='WORD':
        n=t[2].split('-')[0]
        if n not in names:names.append(n)
        cur=[];L['U%d'%(names.index(n)+1)][t[1]].append(cur)
    elif t[0]=='POINTS':v=list(map(int,t[3:]));cur.append(v)
SIGNS={'-':('-',.12,-46),'*':('\u00ba'.encode().decode('latin-1'),.095,-100)}  # The file is read as latin-1
def glyph(w,c,i=0):
    """strokes with baseline y=0, up negative, cap height 100; plus width"""
    if c.isdigit():s=P36[int(c)][i%len(P36[int(c)])];return [[v-(100 if k%2 else 0)for k,v in enumerate(t)]for t in s],max(v for t in s for v in t[::2])
    if c in SIGNS:  # Same scale as the capitals, about 1050 units high, moved to where the sign belongs
        name,k,y=SIGNS[c];t=L[w][name][i%2][0];x0,y0=min(t[::2]),min(t[1::2])  # The first stroke, without the line under the degree sign
        return [[(v-y0)*k+y if q%2 else (v-x0)*k for q,v in enumerate(t)]],(max(t[::2])-x0)*k
    s=L[w][c][i%2];X=[v for t in s for v in t[::2]];Y=[v for t in s for v in t[1::2]];x0,y0,h=min(X),min(Y),max(max(Y)-min(Y),1)
    top,bot=(-100,0)if c.isupper()or c in'bdhkl%'else(-88,0)if c in'ti'else(-62,34)if c in'gpqy'else(-92,34)if c=='j'else(-62,0)
    if c=='f':top=-100
    k=(bot-top)/h;return [[(v-y0)*k+top if q%2 else (v-x0)*k for q,v in enumerate(t)]for t in s],(max(X)-x0)*k
def smooth(t,k,x,y):
    P=[(x+t[i]*k,y+t[i+1]*k)for i in range(0,len(t),2)]
    if len(P)<3:return np.array(P if len(P)>1 else P*2,float)
    P=[P[0]]+P+[P[-1]];o=[]
    for a,b,c,d in zip(P,P[1:],P[2:],P[3:]):
        for u in np.arange(0,1,.125):
            o.append([.5*(2*b[j]+(c[j]-a[j])*u+(2*a[j]-5*b[j]+4*c[j]-d[j])*u*u+(3*b[j]-a[j]-3*c[j]+d[j])*u**3)for j in(0,1)])
    o.append(P[-1]);p=np.array(o)
    q=np.pad(p,((4,4),(0,0)),'edge');return np.mean([q[i:i+len(p)]for i in range(9)],0)
U=4  # units per 1/100 of the digit height
def rdp(p,e):
    a,b=p[0],p[-1];d=b-a;n=np.hypot(*d);r=p-a
    q=np.abs(d[0]*r[:,1]-d[1]*r[:,0])/n if n>1e-6 else np.hypot(*r.T);i=int(q.argmax())
    return np.vstack([rdp(p[:i+1],e)[:-1],rdp(p[i:],e)])if q[i]>e and len(p)>2 else np.array([a,b])
G=[];S=[];P=[]
def add(st,w):
    f=len(S)
    for t in st:
        q=np.round(rdp(smooth(t,1,0,0),.35)*U).astype(int);S.append((len(P),len(q)));P.extend(map(tuple,q))
    G.append((f,len(st),round(w*U)))
NV=10
for d in range(10):
    for v in range(NV):add(*glyph('U35',str(d),v))
CH=''.join(sorted(set('SunMonTueWedThuFriSatJanFebMarAprMayJunJulAugSepOctNovDecsteps')))+'PC-*'  # P for PM, the rest for the temperature. * is the degree sign. At the end so that the other shapes stay the same
for c in CH:
    for v in(0,1):add(*glyph('U35',c,v))
rng=np.random.default_rng(4);T=64
def blur(a):return(a+np.roll(a,1,0)+np.roll(a,-1,0)+np.roll(a,1,1)+np.roll(a,-1,1))/5
g=blur(rng.random((T,T)))*.75+rng.random((T,T))*.25;g=np.argsort(np.argsort(g.ravel()))*16//(T*T)
rows=lambda v,n=12:',\n'.join('    '+', '.join(v[i:i+n])for i in range(0,len(v),n))
credit='''// Made by tools/make_handwriting.py from two open handwriting sets, both CC BY 4.0.
// Digits: writer 36 of "Pen-Based Recognition of Handwritten Digits", E. Alpaydin and F. Alimoglu.
// Letters: writer 35 of "UJI Pen Characters (Version 2)", F. Prat, M. J. Castro, D. Llorens, A. Marzal and J. M. Vilar.
// Changes: strokes scaled, smoothed and reduced to fewer points.
'''
header=credit+f'''#pragma once
#include <pebble.h>

// y is 0 on the baseline and -{100*U} at the top of digits and capitals
#define GLYPH_HEIGHT {100*U}
#define DIGIT_VERSIONS {NV}
#define LETTER_VERSIONS 2
#define GRAIN_SIZE {T}      // A power of 2

typedef struct {{ uint16_t first_point; uint16_t num_points; }} Stroke;
typedef struct {{ uint16_t first_stroke; uint8_t num_strokes; int16_t width; }} Glyph;

extern const char LETTERS[];

// {NV} versions of each digit from 0 to 9, then 2 of each letter in LETTERS
extern const Glyph GLYPHS[];
extern const Stroke STROKES[];
extern const int16_t POINTS[][2];

// Paper grain from 0 to 15, repeats without a seam
extern const uint8_t GRAIN[GRAIN_SIZE * GRAIN_SIZE];
'''
data=credit+f'''#include "handwriting.h"

const char LETTERS[] = "{CH}";

const Glyph GLYPHS[] = {{
{rows(['{%d, %d, %d}'%x for x in G],8)}
}};

const Stroke STROKES[] = {{
{rows(['{%d, %d}'%x for x in S])}
}};

const int16_t POINTS[][2] = {{
{rows(['{%d, %d}'%x for x in P])}
}};

const uint8_t GRAIN[GRAIN_SIZE * GRAIN_SIZE] = {{
{rows([str(x) for x in g],32)}
}};
'''
open(out+'/handwriting.h','w').write(header)
open(out+'/handwriting.c','w').write(data)
