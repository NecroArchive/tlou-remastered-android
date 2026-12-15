import statistics as st
d={}
for row in open('raw.csv'):
 if row.startswith('mix,'):
  _,l,p,w,b,r,m,x,h=row.strip().split(',')
  if int(r):d.setdefault((l,p,w,b),{}).setdefault(int(r),{})[int(m)]=float(x)
assert len(d)==32 and all(len(v)==10 and all(len(t)==5 for t in v.values()) for v in d.values())
for l in '01':
 for a,m in [(0,1),(0,2),(2,3),(2,4),(0,3),(0,4)]:
  y=[st.median(t[a]-t[m] for t in v.values()) for k,v in d.items() if k[0]==l]
  print(l,a,m,'median %.6f min %.6f positive %d/16'%(st.median(y),min(y),sum(x>0 for x in y)))
