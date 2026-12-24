# SPDX-License-Identifier: GPL-3.0-only
# cardiag (2026-12-18): build the DPF or the Fault codes page and its program, the way myNBT's Trip and Fuel is built
#   python -B apps/cardiag/build.py dpf-status | fault-codes      (from the myNBT repository root, our files copied in)
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
# folder: plugin name, program, menu names (Korean car: "ko"; the others as myNBT writes them)
APPS = {"dpf-status": ("DpfStatus", "nbt_dpf", "DPF", "DPF"),
        "fault-codes": ("FaultCodes", "nbt_codes", "고장 코드", "Fault Codes"),
        "nf-gauges": ("NfGauges", "nbt_gauges", "nf-gauges 시험", "nf-gauges test")}
# the texts of the pages behind the second toolbar button (page/template.xml), English in every language (user 2026-12-18)
# but the DPF question, which is the user's own Korean words (2026-12-24)
OPTION_TEXTS = {"dpf-status": {3: "Regeneration", 4: "DPF 강제 소거 요청을 수행하시겠습니까?", 5: "Yes", 6: "No"},
                "fault-codes": {4: "Clear fault codes", 8: "Clear codes now"},
                "nf-gauges": {3: "Temperatures", 4: "DPF", 5: "Transmission", 6: "More"}}
sys.path.insert(0, str(ROOT / "tools/build"))
sys.path.insert(0, str(ROOT / "platform/sport-page/panel"))
import qnx_toolchain as qnx
from idrive_page import build_images, build_library, write_symbols, LANGUAGES


def page(args, stage, app, name, korean, english):
    sys.path.insert(0, str(ROOT / "apps" / app / "panel"))
    from layout import Panel
    shared = ROOT / "platform/sport-page"
    sources = [ROOT / "apps" / app / "page/entry.cpp",
               *(shared / f for f in ("page.cpp", "visit.cpp", "subscriptions.cpp", "tick.cpp"))]
    library = stage / f"lib{name}.so"
    nm, providers = build_library(args, library, sources)
    write_symbols(library, nm, providers, stage / "symbols.txt")
    build_images(stage / f"{name}_ALL_Images.zip", Panel().generate(stage / f"{name}.xml"))
    shutil.copyfile(ROOT / "apps" / app / f"page/{name}.manifest", stage / f"{name}.manifest")
    with ZipFile(stage / f"{name}_ALL_Texts.zip", "w", ZIP_DEFLATED) as texts:
        for language in ["ko", *LANGUAGES]:
            title = korean if language == "ko" else english
            more = "".join(f"{k}={v}\n" for k, v in OPTION_TEXTS[app].items())
            texts.writestr(language + ".txt", f"100000={language}\n1={title}\n2={title}\n{more}")


def program(binary):
    most = ROOT / "platform/most-dsi"
    sources = [ROOT / "reader/cardiag.c", ROOT / "reader/tunnel.cpp", most / "dsi_client.cpp", most / "most/client.cpp"]
    command = [qnx.tool("qcc"), *qnx.CXX_FLAGS, "-I" + most.as_posix(), "-I" + ROOT.as_posix(),
               *(path.as_posix() for path in sources), "-o", binary.as_posix(), "-lm"]
    subprocess.run(command, cwd=binary.parent, check=True)


def package(stage, folder, name, programs):
    payload = folder / "payload"
    shutil.rmtree(payload, ignore_errors=True)
    payload.mkdir()
    with ZipFile(folder / f"{name}.zip", "w") as archive:
        for path in sorted(stage.iterdir()):
            if path.name != "symbols.txt":
                info = ZipInfo(f"{name}/" + path.name)
                info.create_system = 3
                info.external_attr = (0o100755 if path.name in programs else 0o100644) << 16
                archive.writestr(info, path.read_bytes(), compress_type=ZIP_DEFLATED)
            path.replace(payload / path.name)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("app", choices=sorted(APPS))
    parser.add_argument("--fw", type=Path, default=ROOT / "local/hmi-libs", help="two Classic framework libraries")
    args = parser.parse_args()
    args.sdp = qnx.sdp_root()
    args.fw = args.fw.resolve()
    qnx.use_toolchain()
    name, binary, korean, english = APPS[args.app]
    folder = ROOT / "build" / args.app
    folder.mkdir(exist_ok=True, parents=True)
    os.environ["TMP"] = os.environ["TEMP"] = str(folder)
    with tempfile.TemporaryDirectory(dir=folder) as temp:
        stage = Path(temp)
        page(args, stage, args.app, name, korean, english)
        program(stage / binary)
        package(stage, folder, name, (binary,))
    print(folder / f"{name}.zip")


if __name__ == "__main__":
    main()
