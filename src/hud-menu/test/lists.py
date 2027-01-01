# lists.py A B [SA SB] - what differs between two camera lists (and section lists)
import sys,struct
def cams(p):
    b=open(p,'rb').read(); n=struct.unpack_from('<I',b,4)[0]; o={}; at=8+16*n+4
    for i in range(n):
        r=struct.unpack_from('<iiHBBHH',b,8+16*i); o[r[:6]]=b[at:at+8*r[6]]; at+=8*r[6]
    assert at<=len(b) and not any(b[at:]); return o
def secs(p):
    b=open(p,'rb').read(); n,m=struct.unpack_from('<II',b,4); return {struct.unpack_from('<iiiiIH',b,12+24*i) for i in range(n)}
a,b=cams(sys.argv[1]),cams(sys.argv[2]); g=sorted(set(a)-set(b)); h=sorted(set(b)-set(a)); w=[k for k in a if k in b and a[k]!=b[k]]
print('cameras',len(a),len(b),'| only in the first',len(g),g[:4],'| only in the second',len(h),h[:4],'| another road',len(w))
if w:
    d=[max([abs(x-y) for x,y in zip(struct.unpack('<%dh'%(len(a[k])//2),a[k]),struct.unpack('<%dh'%(len(b[k])//2),b[k]))] or [0]) if len(a[k])==len(b[k]) else 999 for k in w]; print('  largest difference',max(x for x in d if x<999) if any(x<999 for x in d) else '-','m; another number of points',sum(x==999 for x in d))
if len(sys.argv)>3: a,b=secs(sys.argv[3]),secs(sys.argv[4]); print('sections',len(a),len(b),'gone',sorted(a-b),'new',sorted(b-a))