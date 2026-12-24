"""verify.py <our programs> <published programs> <the car's libraries>: loader check, imports against the car's real
libraries, and what differs from the published build."""
import re, subprocess, sys
from pathlib import Path
ours, pub, car = map(Path, sys.argv[1:4])
sh = lambda *a: subprocess.run(a, stdout=subprocess.PIPE, stderr=subprocess.STDOUT).stdout.decode(errors="replace")
def syms(p, und):
    r = set()
    for l in sh("readelf", "-W", "--dyn-syms", str(p)).splitlines():
        f = l.split()
        if len(f) >= 8 and f[0][:-1].isdigit() and (f[6] == "UND") == und and f[4] != "LOCAL": r.add(f[7].split("@")[0])
    return r - {""}
have = {p.name: syms(p, False) for p in car.glob("lib*.so*")}
allsyms = set().union(*have.values())
usb = syms(pub / "oneplus_native", True) | syms(pub / "nbt_carplay", True)
bad = 0
for p in sorted(ours.iterdir()):
    need = re.findall(r"NEEDED.*\[(.*)\]", sh("readelf", "-dW", str(p)))
    und = syms(p, True)
    miss = {u for u in und if u not in allsyms and not u.startswith("usbd_")}
    weak = {l.split()[7] for l in sh("readelf", "-W", "--dyn-syms", str(p)).splitlines() if " WEAK " in l and " UND " in l}
    usbbad = {u for u in und if u.startswith("usbd_") and u not in usb}
    chk = sh("/opt/qnx65/bin/qnx-check", str(p)).strip().splitlines()
    q = pub / p.name
    line = "%-20s %s  needs %s" % (p.name, chk[-1][:60] if chk else "?", " ".join(need))
    print(line)
    if miss - weak: print("    NOT IN THE CAR:", sorted(miss - weak)); bad = 1
    if usbbad: print("    usb names the published build does not use:", sorted(usbbad))
    if q.exists():
        a, b = und, syms(q, True)
        cxx = lambda s: {x for x in s if not x.startswith(("_Z", "__cxa", "__gxx", "_Unwind"))}
        print("    new imports:", " ".join(sorted(cxx(a - b))) or "-")
        sa, sb = (set(sh("strings", "-n", "10", str(f)).splitlines()) for f in (p, q))
        own = lambda s: [x for x in sorted(s) if " " in x and "%" in x or ": " in x]
        da, db = [x for x in own(sa - sb) if "qnx65" not in x], own(sb - sa)
        print("    messages only in ours: %d, only in the published one: %d" % (len(da), len(db)))
        if p.name in ("nbt_carplay", "oneplus_native", "native_service"):
            for x in da[:14]: print("       +", x[:130])
            for x in db[:14]: print("       -", x[:130])
sys.exit(bad)