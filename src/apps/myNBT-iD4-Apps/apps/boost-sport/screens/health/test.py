# SPDX-License-Identifier: GPL-3.0-only
# run the Docker tests and composite the four C-rendered preview frames
import os
import shutil
import subprocess
import sys

sys.dont_write_bytecode = True

from PIL import Image
from build import OUTPUT, ROOT, prepare
from qnx_toolchain import sdp_root


def host_tests():
    headers = OUTPUT / "zlib-headers"
    headers.mkdir(parents=True, exist_ok=True)
    for name in ("zlib.h", "zconf.h"):
        shutil.copyfile(sdp_root() / "target/qnx6/usr/include" / name, headers / name)
    docker_config = ROOT / "build/docker-health"
    docker_config.mkdir(exist_ok=True)
    env = dict(os.environ, DOCKER_CONFIG=str(docker_config), MSYS_NO_PATHCONV="1")
    command = ["docker", "run", "--rm", "-v", f"{ROOT}:/src", "qnx-open-host", "sh", "-c",
               "sh /src/apps/boost-sport/screens/health/host.sh"]
    subprocess.run(command, env=env, check=True)


def previews():
    backdrop = Image.open(ROOT / "build/backdrop.png").convert("RGBA")
    assert backdrop.size == (1280, 480)
    for name in ("load", "idle", "unavailable", "max"):
        with Image.open(OUTPUT / f"{name}.png") as panel:
            assert panel.mode == "RGBA" and panel.size == (1024, 374)
            preview = backdrop.copy()
            preview.alpha_composite(panel, (128, 80))
            preview.convert("RGB").save(ROOT / "docs/images" / f"boost-sport-health-{name}.png")


if __name__ == "__main__":
    OUTPUT.mkdir(exist_ok=True, parents=True)
    prepare(OUTPUT)
    host_tests()
    previews()
