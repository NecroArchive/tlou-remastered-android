import collections,statistics as s
v=collections.defaultdict(dict)
for l in open('vma.csv'):
 if not l.startswith('vma,'):print(l.strip());continue
 _,w,n,p,r,m,t=l.split(',')
 if int(r):v[int(w),int(n),int(p)][int(r),int(m)]=float(t)
for k,t in v.items():
 ds=[t[r,0]-t[r,1] for r in range(1,13)]
 print('vma-result',*k,round(s.median(ds),3),sum(d>0 for d in ds))
