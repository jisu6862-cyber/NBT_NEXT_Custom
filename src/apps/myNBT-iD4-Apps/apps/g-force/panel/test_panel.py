# SPDX-License-Identifier: GPL-3.0-only
# verify the built G-Force layout, its single flag action and every installed image
import io
from pathlib import Path
import sys
import xml.etree.ElementTree as ET
from zipfile import ZipFile

from PIL import Image

ROOT = Path(__file__).resolve().parents[3]
sys.path[:0] = [str(ROOT / "platform/sport-page/panel"), str(ROOT / "tools/build")]
from layout_check import check_places

PAYLOAD = ROOT / "build/g-force/page/payload"


def check_layout(images):
    tree = ET.parse(PAYLOAD / "GForce.xml")
    nodes = tree.findall(".//*[@id]")
    ids = [node.get("id") for node in nodes if node.tag != "property"]
    assert len(set(ids)) == len(ids)
    models = {int(m.get("id")): int(m.get("imageId")) for m in tree.findall(".//imageIdModel")}
    assert models.pop(30) == 56892
    states = tree.findall(".//toolbarHmiState")
    assert [len(s.findall("components/image")) for s in states] == [42]
    assert [b.get("action") for b in states[0].findall(".//button")] == ["21"]
    assert states[0].find(".//button[@action='21']").get("imageModel") == "30"
    assert set(models) == set(range(200, 242))
    assert check_places(tree, models, images) == set(models) - {200, 205, 206, *range(233, 241)}


def check_images(images):
    assert set(images) == set(range(55000, 55213))
    for arm in range(4):
        for level in range(21):
            image = images[55001+21*arm+level]
            for i in range(20):
                pos = 2+7*i
                if arm in (0, 3):
                    pos = 137-pos
                pixel = image.getpixel((pos, 9) if arm < 2 else (9, pos))
                colors = ("1a1f27", "f2f4f7") if i < 16 else ("3a1216", "e7222e")
                assert pixel == (*bytes.fromhex(colors[i < level]), 255)
    for level in range(-15, 16):
        for i in range(-15, 16):
            lit = min(level, 0) <= i <= max(level, 0)
            color = "81c4ff" if not i else "f2f4f7" if lit else "1a1f27"
            assert images[55131+level].getpixel((round((i+15)*260/31)+2, 8)) == (*bytes.fromhex(color), 255)
    for level in range(31):
        for i in range(30):
            color = "f2f4f7" if i < level else "1a1f27"
            assert images[55085+level].getpixel((round((i+.5)*256/30), 8)) == (*bytes.fromhex(color), 255)
    for base in (55147, 55159, 55172, 55185):
        assert len({images[base+i].tobytes() for i in range(12)}) == 12
        assert not images[base+11].getbbox()
    alpha = images[55000].getchannel("A")
    assert images[55000].size == (1024, 374) and alpha.histogram()[0] > 0.95 * 1024 * 374
    assert not any(alpha.crop(box).getbbox() for box in ((0, 0, 1024, 4), (0, 370, 1024, 374), (0, 0, 4, 374)))


def main():
    archive = PAYLOAD / "GForce_ALL_Images.zip"
    assert archive.stat().st_size < 900000
    with ZipFile(archive) as db:
        assert len(db.namelist()) == 213 and db.testzip() is None
        images = {int(Path(n).stem): Image.open(io.BytesIO(db.read(n))).convert("RGBA") for n in db.namelist()}
    check_layout(images)
    check_images(images)
    print(len(images), "installed images verified")


if __name__ == "__main__":
    main()
