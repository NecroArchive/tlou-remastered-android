import sys, collections, statistics as st
v=collections.defaultdict(dict)
for row in open(sys.argv[1]):
    line=row.strip().split(',')
    if line[0]=='mix':
        _,scene,loc,wr,cov,dirt,n,r,m,t,h=line
        key=(scene,n,loc,wr,cov,dirt)
    elif line[0]=='page':
        _,f,w,r,m,t=line
        key=('page',f,w)
    else:
        print(row.strip())
        continue
    if int(r): v[key][int(r),int(m)]=float(t)
summary=collections.defaultdict(list)
for k,t in sorted(v.items()):
    if k[0]=='page':
        a,b=[st.median(t[r,m] for r in range(1,11)) for m in (0,1)]
        print('page-ns',*k[1:],round(a,2),round(b,2),round(a-b,2))
        continue
    for a,b in [(0,1),(0,2),(0,3),(0,4),(1,3),(2,4)]:
        d=st.median(t[r,a]-t[r,b] for r in range(1,11))
        summary[k[:2]+(a,b)].append(d)
for k,ds in sorted(summary.items()):
    assert len(ds)==16
    print('mix-ms',*k,round(st.median(ds),6),sum(d>0 for d in ds),round(min(ds),6))
