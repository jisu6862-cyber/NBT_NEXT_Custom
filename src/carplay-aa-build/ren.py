import sys, subprocess, re
for f in sys.argv[1:]:
    d = bytearray(open(f, "rb").read())
    m = re.search(r"\.dynstr\s+STRTAB\s+\S+ (\S+) (\S+)", subprocess.run(["readelf", "-SW", f], stdout=subprocess.PIPE).stdout.decode())
    o, n = int(m[1], 16), int(m[2], 16); i = d.find(b"\0errno\0", o, o + n)
    if i >= 0: d[i + 5] = ord("O"); open(f, "wb").write(d); print("renamed in", f)