# slim.py in out: the script without comments and indentation, line for line the same, so errors keep their line numbers. VISE takes no script over 262144 bytes
import sys,re,os
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
t=open(sys.argv[1],newline='').read().replace('\r\n','\n'); o=[]; i=0; n=len(t); keep=''
def longend(i):
    m=re.match(r'\[(=*)\[',t[i:i+12])
    return t.index(']'+m[1]+']',i)+len(m[1])+2 if m else None
line=True
while i<n:
    c=t[i]
    if line and c in ' \t': i+=1; continue
    if c=='\n':
        while o and o[-1] in ' \t': o.pop()
        o.append(c); i+=1; line=True; continue
    start=line; line=False
    if t.startswith('--',i):
        if t.startswith('--!',i) and start: j=t.index('\n',i); o.extend(t[i:j]); i=j; continue
        j=longend(i+2) if t.startswith('[',i+2) else None
        if j: o.append(' '); o.extend('\n'*t.count('\n',i,j)); i=j
        else: j=t.find('\n',i); i=n if j<0 else j
        continue
    if c in '"\'`':
        j=i+1
        while t[j]!=c: j+=2 if t[j]=='\\' else 1
        o.extend(t[i:j+1]); i=j+1; continue
    if c=='[':
        j=longend(i)
        if j: o.append(t[i:j]); i=j; continue
    o.append(c); i+=1
from slim_new import squeeze
r=squeeze(''.join(o)); assert r.count('\n')==t.count('\n'); open(sys.argv[2],'w',newline='').write(r)
b=len(r.encode()); print('%d -> %d bytes, %.0f%% of the limit'%(len(t.encode()),b,100*b/262144)); assert b<262144
