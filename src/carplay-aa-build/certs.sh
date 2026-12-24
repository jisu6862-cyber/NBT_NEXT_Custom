# disposable test identities, as scripts/Test-QnxTls.py makes them
mkdir -p /tmp/t && cd /tmp/t && [ -f lab-client-key.pem ] && exit 0
printf 'basicConstraints=critical,CA:TRUE,pathlen:0\nkeyUsage=critical,keyCertSign,cRLSign\n' > ca.ext
openssl req -newkey rsa:2048 -nodes -keyout ca.key -out ca.csr -subj "/CN=Disposable QNX laboratory CA" 2>/dev/null
openssl x509 -req -in ca.csr -signkey ca.key -out lab-ca.pem -days 5000 -sha256 -extfile ca.ext 2>/dev/null
for r in server client; do
 printf "basicConstraints=critical,CA:FALSE\nsubjectAltName=DNS:qnx-aa-lab.local\nextendedKeyUsage=${r}Auth\nkeyUsage=critical,digitalSignature,keyEncipherment\n" > $r.ext
 openssl req -newkey rsa:2048 -nodes -keyout lab-$r-key.pem -out $r.csr -subj "/CN=qnx-aa-lab.local" 2>/dev/null
 openssl x509 -req -in $r.csr -CA lab-ca.pem -CAkey ca.key -CAcreateserial -out lab-$r.pem -days 5000 -sha256 -extfile $r.ext 2>/dev/null
done; ls *.pem