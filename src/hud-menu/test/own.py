# own.py ZIP CAMERAS - the list made without the road store against the same rule here (pack_fv.py's own())
import sys,struct,math,zipfile
k=zipfile.ZipFile(sys.argv[1]).read('speedcam_k.bin'); n=struct.unpack_from('<I',k,8)[0]; ad=lambda a,b:abs((a-b+180)%360-180); R={}
for i in range(n):
    l,v=chr(k[36+32*i]),k[37+32*i]; a=[(lambda x,y,h:(x/1e7,y/1e7,h%360))(*struct.unpack_from('<iiH',k,38+32*i+10*j)) for j in range(3)]
    if not 20<=v<=130: continue
    la,lo=a[0][:2]; c=math.cos(math.radians(la)); q=[((p[1]-lo)*111320*c,(p[0]-la)*111320) for p in a]; m=0; o=[]
    for j in (1,2): d=math.dist(q[j],q[j-1]); m+=d; o.append(tuple(map(round,(*q[j],m,min(60,10+d/2*math.tan(math.radians(ad(a[j][2],a[j-1][2])/4)))))))
    r=(round(la*1e6),round(lo*1e6),v,{'S':2,'T':1,'A':3,'B':4}[l],0,a[0][2])
    if r not in R: R[r]=o
b=open(sys.argv[2],'rb').read(); N=struct.unpack_from('<I',b,4)[0]; at=8+16*N+4; bad=near=0
for i in range(N):
    r=struct.unpack_from('<iiHBBHH',b,8+16*i); w=[struct.unpack_from('<hhHH',b,at+8*j) for j in range(r[6])]; at+=8*r[6]; g=R.pop(r[:6],None)
    if g!=w:
        if g and len(g)==len(w) and max(abs(x-y) for p,q in zip(g,w) for x,y in zip(p,q))<=1: near+=1
        else: bad+=1
print('own points:',N,'cameras, 1 m of rounding',near,', different',bad,', missing',len(R))