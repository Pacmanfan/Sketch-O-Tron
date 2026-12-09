import re,collections,sys
U='18446744073709551615'
def check(path):
    T=collections.defaultdict(dict); R=collections.defaultdict(dict)
    for r in open(path):
        r=r.rstrip('\n')
        if r.startswith('T '):
            m=re.match(r'T (\S+)\s+simplify\s+(\d+) min\s+(\d+) cap\s+(\d+) strokes\s+(\d+) points\s+(\d+) longest\s+(\d+) raw (\w+) merged\s+(\d+) (\w+) segs\s+(\d+) (\w+)',r)
            name,si,mi,cap,st,pts,lo,raw,mn,mc,sn,sc=m.groups()
            T[(name,si,mi)][int(cap)]=dict(strokes=int(st),longest=int(lo),raw=raw,mn=int(mn),mc=mc,sn=int(sn),sc=sc)
        else:
            m=re.match(r'R (\S+)\s+passes (\d) cap\s+(\d+) strokes\s+(\d+) longest\s+(\d+) raw (\w+) segs\s+(\d+) (\w+)',r)
            name,pa,cap,st,lo,raw,sn,sc=m.groups()
            R[(name,pa)][int(cap)]=dict(strokes=int(st),longest=int(lo),raw=raw,sn=int(sn),sc=sc)
    out=[]
    bad=split=total=0
    for k,v in T.items():
        u=v[int(U)]
        for cap,d in v.items():
            if cap==int(U): continue
            total+=1
            if d['strokes']!=u['strokes']: split+=1
            if d['mc']!=u['raw'] or d['mn']!=u['strokes']: bad+=1
    out.append('outlines: %d traces at a stroke limit, %d in more strokes than without a limit, %d whose pieces put end to end are NOT the strokes traced without a limit'%(total,split,bad))
    bad=split=total=0
    for k,v in R.items():
        u=v[int(U)]
        for cap,d in v.items():
            if cap==int(U): continue
            total+=1
            if d['strokes']!=u['strokes']: split+=1
            if d['sc']!=u['sc'] or d['sn']!=u['sn']: bad+=1
    out.append('sketch:   %d roughenings at a stroke limit, %d in more strokes, %d whose line segments are NOT those without a limit'%(total,split,bad))
    return out
for p in sys.argv[1:]:
    print(p)
    for l in check(p): print('  '+l)
