import re,collections,sys
def runs(f):
    out=[]
    for l in open(f):
        m=re.match(r'RUN \S+: device stack below the root (\d+) bytes', l)
        if m: out.append(int(m.group(1)))
    return out
z=runs(sys.argv[1]); w=runs(sys.argv[2])
rows=[]
for l in open(sys.argv[3]):
    m=re.match(r'^    (\S+)\s+(lines|pattern|crosshatch)\s+(upload|gallery)\s+stack\s+(\d+) B,\s+(\d+) points(.*)$', l.rstrip())
    if m and not m.group(6).strip(): rows.append((m.group(1),m.group(2),m.group(3),int(m.group(5))))
print(len(rows), len(z), len(w))
agg=collections.defaultdict(list)
for i,(r,a,b) in enumerate(zip(rows,z,w)):
    agg[r[1]].append((a,b,r[0],r[2],i+1))
for lk in ('lines','pattern','crosshatch'):
    v=agg[lk]
    cz=collections.Counter(x[0] for x in v); cw=collections.Counter(x[1] for x in v)
    print(lk,'application only:',sorted(cz.items(),reverse=True)[:7])
    print(lk,'with the worst file-system leaf:',sorted(cw.items(),reverse=True)[:7])
    print('   deepest application only',max(v), '; deepest with the leaf',max(v,key=lambda x:x[1]))
