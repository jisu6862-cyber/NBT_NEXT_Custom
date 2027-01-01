# made.py DIR ZIP - changed copies of the user's list for the tests; prints nothing of the list itself
import sys,struct,zipfile,io
D,Z=sys.argv[1:]; z=zipfile.ZipFile(Z); k=bytearray(z.read('speedcam_k.bin'))
def zipped(name,b,how=zipfile.ZIP_DEFLATED,inner='speedcam_k.bin',level=9):
    with zipfile.ZipFile(D+'/'+name,'w',how,compresslevel=level if how else None) as o: o.writestr('speedcam.ini','20270201'); o.writestr(inner,bytes(b))
open(D+'/speedcam_k.bin','wb').write(k); zipped('stored.zip',k,zipfile.ZIP_STORED); zipped('fast.zip',k,level=1); zipped('folder.zip',k,inner='data/SPEEDCAM_K.BIN')
n=struct.unpack_from('<I',k,8)[0]; q=lambda i:36+32*i
c=bytearray(k); struct.pack_into('<I',c,4,20270201)
S=[i for i in range(n) if chr(c[q(i)])=='S' and c[q(i)+1]==60][:3]
c[q(S[0])+1]=50                                                    # another limit
la,=struct.unpack_from('<i',c,q(S[1])+2); struct.pack_into('<i',c,q(S[1])+2,la+450)          # moved 5 m
for j in range(3): la,lo=struct.unpack_from('<ii',c,q(S[2])+2+10*j); struct.pack_into('<ii',c,q(S[2])+2+10*j,la+300000,lo+70000)    # 3.4 km on: a new one
A=[i for i in range(n-1) if chr(c[q(i)])=='A' and chr(c[q(i+1)])=='B' and c[q(i)+1]==c[q(i+1)+1]==100][:2]
for i in (A[0],A[0]+1): c[q(i)+1]=80                               # a section with another limit
del c[q(A[1]+1):q(A[1]+2)]; struct.pack_into('<I',c,8,n-1)         # a section's end is gone
zipped('new.zip',c); print('changed',S,A)
b=bytearray(open(Z,'rb').read()); b[900000]^=0xff; open(D+'/broken.zip','wb').write(b); open(D+'/short.zip','wb').write(open(Z,'rb').read()[:1500000])
with zipfile.ZipFile(D+'/other.zip','w') as o: o.writestr('hello.txt','x')
g=bytearray(k); g[36:36+32*3000]=bytes(32*3000); zipped('garbage.zip',g); zipped('small.zip',k[:5000]); zipped('text.zip',b'FINE'+b'0'*3000000)