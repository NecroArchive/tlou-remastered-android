from statistics import median
import csv,collections
d=collections.defaultdict(dict)
for _,s,l,c,r,v,ms,w,n,h in csv.reader(open('handoff.csv')):
 if int(r):d[s,l,c,r][v]=(float(ms),float(w),h)
assert len(d)==270 and all(v['0'][2]==v['1'][2] for v in d.values())
for s in '012':
 for l in '01':
  for c in '138':
   print(s,l,c,*[round(median(v['0'][i]-v['1'][i] for k,v in d.items() if k[:3]==(s,l,c)),6) for i in [0,1]])
