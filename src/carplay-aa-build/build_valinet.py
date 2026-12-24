"""Build valinet's programs with our own GCC (image qnx65-x86), through valinet's scripts/build_all.py and build_qnx.py.

  python3 build_valinet.py <valinet source> <NBT-AAD 41975f2> <dl folder> <output folder>
The source folder is only read. Not built here (the published files stay in use): the BMW menu plugin
libNbtAndroidAutoMain.so (needs BMW's and QNX's C++ headers), its loader, accessory_window and nbt_decoder (FFmpeg)."""
import os, shutil, subprocess, sys
from pathlib import Path

src, aad, dl, out = (Path(p).resolve() for p in sys.argv[1:5])
sys.path.insert(0, str(src / "scripts"))
sys.dont_write_bytecode = True
import build_all, build_qnx, carplay_deps

# the toolchain: our qcc translator and GNU tools in the folder layout build_qnx.py looks for
sdp = Path("/tmp/nosdp"); tools = sdp / "host/linux/x86/usr/bin"; tools.mkdir(parents=True, exist_ok=True)
for name, target in {"qcc": "/opt/qnx65/bin/qcc", **{"ntox86-" + t: "/opt/qnxgcc/i386-pc-nto-qnx6.5.0/bin/" + t
                                                     for t in ("ar", "nm", "readelf", "strip")}}.items():
    link = tools / name
    if not link.exists():
        link.symlink_to(target)
os.environ["NBT_QNX650"] = str(sdp); os.environ["QNX_CONFIGURATION"] = "/nonexistent"

# sources already fetched and checked by get.sh / already on the PC
carplay_deps.checkout = lambda name, tag, commit, url: dl / name
build_all.git = lambda *a, cwd=None: build_all.NBT_AAD_REVISION if "rev-parse" in a else ""
import hashlib
def add_mbedtls(stage):
    top = dl / "mbedtls-3.6.7"
    for p in sorted(top.rglob("*")):
        if p.is_file():
            data, name = p.read_bytes(), p.relative_to(dl).as_posix()
            if name.endswith("/library/x509.c"):
                data = build_all.patch_x509_empty_name(build_all.patch_x509(data.decode())).encode()
            if name.endswith("/include/mbedtls/mbedtls_config.h"):
                text = data.decode()
                for option in build_all.MBEDTLS_DISABLED:
                    assert text.count("\n#define " + option + "\n") == 1, option
                    text = text.replace("\n#define " + option + "\n", "\n/* disabled " + option + " */\n")
                data = text.encode()
            stage.add(name, data)

work, programs = out / "work", out / "programs"
shutil.rmtree(work, ignore_errors=True); shutil.rmtree(programs, ignore_errors=True)
work.mkdir(parents=True); programs.mkdir(parents=True)
stage = build_all.Stage(work)
add_mbedtls(stage); build_all.add_nbt_aad(stage, aad); build_all.add_repo_sources(stage); carplay_deps.add_carplay_deps(stage)

SKIP = ("aa_entry_plugin.cpp", "aa_loader.c", "accessory_window.c")
keep_going = "-k" in sys.argv
failed = []
real = build_qnx.Build.run_all
def run_all(self, jobs, quiet=False):
    todo = [(a, c) for a, c in jobs if not any(s in map(str, a) for s in SKIP)]
    results = iter(real(self, todo, quiet))
    got = [True if any(s in map(str, a) for s in SKIP) else next(results) for a, c in jobs]
    for (a, c), ok in zip(jobs, got):
        if not ok: failed.append(" ".join(map(str, a[-6:])))
    return [True] * len(got) if keep_going else got
build_qnx.Build.run_all = run_all
build_qnx.check_loader = lambda path: None
try:
    build_qnx.build(work, programs, Path("/nonexistent"), out / "build.log")
except (SystemExit, FileNotFoundError) as e:
    print("stopped:", e)
print("failed commands:", len(failed)); [print("  ", f) for f in failed[:60]]
print("built:", *(f"{p.name}({p.stat().st_size})" for p in sorted(programs.iterdir())))
sys.exit(1 if failed else 0)