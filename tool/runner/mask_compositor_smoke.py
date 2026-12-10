#!/usr/bin/env python3
"""Capture local CSS mask cases on the X11 GL+Cairo shell."""

import os
import subprocess
import tempfile
import time
from pathlib import Path

from PIL import Image, ImageGrab


ROOT = Path(__file__).resolve().parents[2]
BASE_STYLE = (
    "body{margin:0;background:white}"
    ".box{position:absolute;left:20px;top:20px;width:120px;height:80px;"
    "background:red}"
)
CASES = {
    "gradient_leaf": (
        '<div class="box" style="mask-image:linear-gradient(to right,black,transparent)"></div>',
        [(25, 50, "red"), (135, 50, "white")],
    ),
    "gradient_child": (
        '<div class="box" style="background:transparent;mask-image:linear-gradient(to right,black,transparent)"><div style="width:120px;height:80px;background:red"></div></div>',
        [(25, 50, "red"), (135, 50, "white")],
    ),
    "alpha_url": (
        '<div class="box" style="mask-image:url(mask.png);mask-size:60px 40px;mask-repeat:no-repeat;mask-position:30px 20px"></div>',
        [(55, 50, "white"), (85, 50, "red"), (115, 50, "white")],
    ),
    "vertical_png": (
        '<div class="box" style="mask-image:url(vertical.png);mask-repeat:no-repeat"></div>',
        [(50, 25, "red"), (50, 85, "white")],
    ),
    "vertical_svg_repeat": (
        '<div class="box" style="mask-image:url(vertical.svg)"></div>',
        [(50, 35, "red"), (50, 65, "white")],
    ),
    "two_layers": (
        '<div class="box" style="mask-image:linear-gradient(to right,black 24%,transparent 25%),linear-gradient(to right,transparent 74%,black 75%)"></div>',
        [(35, 50, "red"), (80, 50, "white"), (130, 50, "red")],
    ),
    "opacity": (
        '<div class="box" style="opacity:.5;mask-image:linear-gradient(to right,black 49%,transparent 50%)"></div>',
        [(35, 50, "pink"), (120, 50, "white")],
    ),
    "transform": (
        '<div class="box" style="transform:translateX(40px);mask-image:linear-gradient(to right,black 49%,transparent 50%)"></div>',
        [(75, 50, "red"), (160, 50, "white")],
    ),
    "composited_child": (
        '<div class="box" style="background:transparent;mask-image:linear-gradient(to right,black 49%,transparent 50%)"><div style="width:120px;height:80px;background:red;will-change:transform"></div></div>',
        [(35, 50, "red"), (120, 50, "white")],
    ),
    "changed_position": (
        '<div id="target" class="box" style="mask-image:url(mask.png);mask-size:60px 40px;mask-repeat:no-repeat;mask-position:0 20px"></div><script>onload=function(){let e=document.getElementById("target");e.style.maskPosition="30px 20px"}</script>',
        [(55, 50, "white"), (85, 50, "red")],
    ),
    "scroll": (
        '<div class="box" id="s" style="overflow:auto;mask-image:linear-gradient(to right,black 49%,transparent 50%)"><div style="width:300px;height:80px;background:red"></div></div><script>onload=function(){document.getElementById("s").scrollLeft=40}</script>',
        [(35, 50, "red"), (120, 50, "white")],
    ),
    "transformed_child": (
        '<div class="box" style="background:transparent;mask-image:linear-gradient(to right,black 49%,transparent 50%)"><div style="width:120px;height:80px;background:red;transform:translateX(40px);will-change:transform"></div></div>',
        [(70, 50, "red"), (100, 50, "white")],
    ),
    "scroll_alpha_background": (
        '<div class="box" style="background:rgba(255,0,0,.5);overflow:auto;mask-image:linear-gradient(to right,black 49%,transparent 50%)"><div style="width:300px;height:80px"></div></div>',
        [(35, 50, "pink"), (120, 50, "white")],
    ),
    "missing_image": (
        '<div class="box" style="mask-image:url(missing.png);mask-repeat:no-repeat"></div>',
        [(35, 50, "white")],
    ),
    "overlapping_layers": (
        '<div class="box" style="mask-image:linear-gradient(rgba(0,0,0,.5),rgba(0,0,0,.5))"><div style="width:120px;height:80px;background:blue;will-change:transform"></div></div>',
        [(70, 50, "light_blue")],
    ),
}
EXPECTED = {
    "red": (255, 0, 0),
    "white": (255, 255, 255),
    "pink": (255, 128, 128),
    "light_blue": (128, 128, 255),
}
# CSS Masking applies the mask after composing the element and its descendants.
# Separate composited layers currently apply it to each draw instead.
KNOWN_FAILURES = {"overlapping_layers"}


def main():
    binary = ROOT / "Starfish"
    if not binary.exists():
        raise SystemExit(f"Build the X11 GL+Cairo shell first: {binary}")
    if "DISPLAY" not in os.environ:
        raise SystemExit("Run under xvfb-run")

    with tempfile.TemporaryDirectory(prefix="starfish-mask-") as directory:
        workdir = Path(directory)
        mask = Image.new("RGBA", (60, 40), (0, 0, 0, 0))
        for x in range(30, 60):
            for y in range(40):
                mask.putpixel((x, y), (0, 0, 0, 255))
        mask.save(workdir / "mask.png")
        vertical = Image.new("RGBA", (120, 80), (0, 0, 0, 0))
        for x in range(120):
            for y in range(20):
                vertical.putpixel((x, y), (0, 0, 0, 255))
        vertical.save(workdir / "vertical.png")
        (workdir / "vertical.svg").write_text(
            '<svg xmlns="http://www.w3.org/2000/svg" width="96" height="96">'
            '<rect y="10" width="96" height="20" fill="white"/></svg>'
        )

        failed = []
        expected_failures = 0
        for name, (body, samples) in CASES.items():
            page = workdir / f"{name}.html"
            page.write_text(
                "<!doctype html><html><head><meta charset='utf-8'><style>"
                + BASE_STYLE
                + "</style></head><body>"
                + body
                + "</body></html>"
            )
            process = subprocess.Popen(
                [str(binary), page.as_uri(), "--width=200", "--height=140"],
                stdout=subprocess.DEVNULL,
                stderr=subprocess.DEVNULL,
            )
            try:
                time.sleep(2)
                if process.poll() is not None:
                    raise RuntimeError(f"Starfish exited with {process.returncode}")
                subprocess.run(
                    ["xdotool", "search", "--name", "Starfish", "windowmove", "0", "0"],
                    check=True,
                    stdout=subprocess.DEVNULL,
                )
                image = ImageGrab.grab(xdisplay=os.environ["DISPLAY"]).convert("RGB")
                mismatches = []
                for x, y, expected in samples:
                    actual = image.getpixel((x, y))
                    if any(abs(a - b) > 15 for a, b in zip(actual, EXPECTED[expected])):
                        mismatches.append((x, y, expected, actual))
                if mismatches:
                    if name in KNOWN_FAILURES:
                        expected_failures += 1
                        print(f"XFAIL {name}: {mismatches}")
                    else:
                        failed.append(name)
                        print(f"FAIL {name}: {mismatches}")
                else:
                    if name in KNOWN_FAILURES:
                        failed.append(name)
                        print(f"XPASS {name}: remove the expected failure")
                    else:
                        print(f"PASS {name}")
            except Exception as error:
                failed.append(name)
                print(f"FAIL {name}: {error}")
            finally:
                process.terminate()
                try:
                    process.wait(timeout=2)
                except subprocess.TimeoutExpired:
                    process.kill()
                    process.wait()

    print(f"{len(CASES) - len(failed) - expected_failures} passed, "
          f"{expected_failures} expected failure")
    return bool(failed)


if __name__ == "__main__":
    raise SystemExit(main())
