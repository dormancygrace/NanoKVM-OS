import sys,statistics as s
from collections import defaultdict
d=defaultdict(lambda: defaultdict(list)); rss=defaultdict(lambda: defaultdict(list))
for l in open(sys.argv[1]):
    f=l.split()
    if len(f)!=5 or not f[3].isdigit(): print('?',l.strip()); continue
    d[f[2]][f[1]].append(int(f[3])/1000); rss[f[2]][f[1]].append(int(f[4]))
print('| work | base ms (range) | profile ms (range) | change of medians | pairs with profile faster | RSS kB |')
for w,v in d.items():
    b,p=v['base'],v['prof']; m=s.median
    print(f"| {w} | {m(b):.0f} ({min(b):.0f}-{max(b):.0f}) | {m(p):.0f} ({min(p):.0f}-{max(p):.0f}) | {100*(m(p)/m(b)-1):+.1f} % | {sum(x>y for x,y in zip(b,p))}/{len(b)} | {m(rss[w]['base']):.0f}, {m(rss[w]['prof']):.0f} |")
