import re,sys,collections
S=collections.defaultdict(dict); P=collections.defaultdict(dict); L=[]
for line in open(sys.argv[1]):
    if not line.startswith('R15'): continue
    kind=line[4]
    if kind in 'SP':
        m=re.match(r'R15 (\w) (\S+)\s+(\S+(?: \S+)*?)\s+work\s+(\S+): (.*)',line)
        k,pic,combo,work,rest=m.groups()
        (S if k=='S' else P)[(pic,combo)][work]=rest
    else: L.append(line.rstrip())
def field(rest,name,cast=float):
    m=re.search(name+r'\s+(\S+)',rest)
    return cast(m.group(1).rstrip(',')) if m else None
order=['unlimited','96000','48000','32000','24576','20000','12000','6144']
twice_diff=sum('twice DIFFERENT' in r for d in P.values() for r in d.values())
print('runs of the pipeline made twice with the same working memory: %d, of them different: %d'%(sum(len(d) for d in P.values()),twice_diff))
combos=[]
for (pic,combo) in P:
    if combo not in combos: combos.append(combo)
for combo in combos:
    print('\n== '+combo)
    for (pic,c),d in P.items():
        if c!=combo: continue
        s=S.get((pic,c),{})
        def distinct(dd,name,cast=str):
            return len(set(field(dd[w],name,cast) for w in dd if field(dd[w],name,cast) is not None))
        errs=[w for w in order if w in d and 'twice' not in d[w]]
        okw=[w for w in order if w in d and 'twice' in d[w]]
        line='%-13s'%pic
        if s:
            oks=[w for w in order if w in s and 'converted' in s[w]]
            ss={w:s[w] for w in oks}
            line+=' converted: %d distinct; strokes: count %s, set-crc %d distinct, points-crc %d distinct, length %.2f..%.2f, ink not in ref max %d, ref ink missing max %d |'%(
                distinct(ss,'converted'), '/'.join(str(field(ss[w],'strokes',int)) for w in oks), distinct(ss,'set-crc'), distinct(ss,'points-crc'),
                min(field(ss[w],'length') for w in oks), max(field(ss[w],'length') for w in oks),
                max(field(ss[w],'not in ref',int) for w in oks), max(field(ss[w],'ref not in it',int) for w in oks))
        dd={w:d[w] for w in okw}
        if dd:
            ref=dd.get('unlimited')
            def rng(name):
                v=[field(dd[w],name) for w in okw]; return '%.1f..%.1f'%(min(v),max(v))
            line+=' path: %d distinct of %d; tier %s; points %s length %s joins %s blank %s bridges %s; ink beside ref max %d, ref ink missing max %d'%(
                distinct(dd,'path'),len(dd),'/'.join(str(field(dd[w],'tier',int)) for w in okw),rng('points'),rng('length'),rng('joins'),rng('blank'),rng('bridges'),
                max(field(dd[w],'not in ref',int) for w in okw), max(field(dd[w],'ref not in it',int) for w in okw))
        if errs: line+=' | refused at '+', '.join('%s (%s)'%(w,d[w][:40]) for w in errs)
        notes=set(re.search(r'note: (.*)',d[w]).group(1)[:70] for w in okw if 'note:' in d[w])
        if notes: line+=' | notes: '+' ; '.join(sorted(notes))
        print(line)
