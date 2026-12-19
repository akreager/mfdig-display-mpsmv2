"""Rebuild the HW1.5 operator panel from a local commit in isolation.

Never uploads, opens a device or replaces earlier evidence. Also rebuilds the
mfdig_poc demo and requires it to match the installed recovery image.
"""
import json
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
BASE = "9ef8f17b640120fba81f5d97316a5f210adb9308"
DEMO_SHA256 = "8879579cd3e35096998170175339e1108b1e7cf8efbe3eabf63fc404484af06d"  # ca7d434 recovery image
os.chdir(ROOT)
ref = sys.argv[1] if len(sys.argv) > 1 else "HEAD"
sha = subprocess.check_output(["git", "rev-parse", "--verify", "--end-of-options",
                               ref+"^{commit}"], text=True).strip()
subprocess.run(["git", "merge-base", "--is-ancestor", BASE, sha], check=True)
dest = ROOT.parent / "evidence" / ("HW1.5-MPSMV2-PANEL-"+sha[:7])
if dest.exists():
    dest = Path(tempfile.mkdtemp(prefix=dest.name+"-repeat-", dir=dest.parent))
else:
    dest.mkdir(parents=True)
print(dest, flush=True)
commands = []
os.environ["PLATFORMIO_SETTING_ENABLE_TELEMETRY"] = "no"


def run(command, log):
    args = shlex.split(command)
    commands.append(command)
    print(command, flush=True)
    with (dest/log).open("a") as output:
        subprocess.run(args, stdout=output, stderr=subprocess.STDOUT, check=True)


(ROOT/"build").mkdir(exist_ok=True)
with tempfile.TemporaryDirectory(dir=ROOT/"build") as tmp:
    os.chdir(tmp)
    run(f"git clone --quiet --no-hardlinks --no-checkout {shlex.quote(str(ROOT))} src", "checkout.log")
    os.chdir("src")
    run(f"git checkout --detach {sha}", "checkout.log")
    if subprocess.check_output(["git", "status", "--porcelain"]):
        raise RuntimeError("dirty checkout")
    commands += ["export PLATFORMIO_SETTING_ENABLE_TELEMETRY=no"]
    run("python3 -m venv --without-pip .venv", "dependencies.log")
    run("uv pip install --python .venv/bin/python3 -r requirements.txt cmake==3.31.10", "dependencies.log")
    os.environ["VIRTUAL_ENV"] = str(Path(".venv").resolve())
    os.environ["PATH"] = os.environ["VIRTUAL_ENV"]+"/bin:"+os.environ["PATH"]
    commands.append("source .venv/bin/activate")
    for cmd in ("python3 --version", "uv --version", "cmake --version", "g++ --version",
                "python3 -m platformio --version", "uv pip freeze"):
        run(cmd, "versions.log")
    run("python3 tools/test.py", "upstream.log")
    for log in Path("artifacts").glob("host-*"):
        shutil.copy(log, dest)
    run("python3 tools/panel_host.py --out build/panel/export", "panel-host.log")
    shutil.copytree("build/panel/export", dest/"preview")
    run("python3 tools/build_panel_font.py --check", "font-check.log")
    run("python3 tools/mfdig_host.py", "demo.log")
    run("python3 -m platformio run -e mfdig_panel", "build.log")
    run("python3 tools/validate_panel.py", "image.json")
    run("python3 -m platformio run -e mfdig_poc", "demo-build.log")
    run("python3 tools/validate_mfdig.py", "demo-image.json")
    shutil.copy(".pio/build/mfdig_panel/firmware.bin", dest)
    shutil.copy(".pio/build/mfdig_panel/firmware.elf", dest)
    shutil.copy("docs/MFDIG_PANEL.md", dest)

os.chdir(dest)
image = json.loads(Path("image.json").read_text())
demo = json.loads(Path("demo-image.json").read_text())
if demo["sha256"] != DEMO_SHA256:
    raise RuntimeError("mfdig_poc no longer reproduces the recovery image")
build = Path("build.log").read_text()
ram = next(line for line in build.splitlines() if line.startswith("RAM:"))
flash = next(line for line in build.splitlines() if line.startswith("Flash:"))
packages = build.split("PACKAGES:", 1)[1].split("LDF:", 1)[0].strip()
ctest = next(line for p in sorted(dest.glob("host-test-*.log"))
             for line in p.read_text().splitlines() if "tests passed" in line)
panel = Path("panel-host.log").read_text().strip().splitlines()
versions = Path("versions.log").read_text()
tools = [line for line in versions.splitlines() if line.startswith(
    ("Python ", "uv ", "cmake version", "g++ ", "PlatformIO Core", "pillow=="))]
Path("README.md").write_text(f"""# HW1.5 Select Mini V2 operator panel, protocol 2

Upstream gadorach/mpsm-display at {BASE}
Local commit {sha}
Target mfdig_panel, ESP8266 Arduino, espressif8266 4.2.1, 26 MHz crystal, 80 MHz CPU.
The generic ESP-01 board banner lists 1 MB. Both image headers passed the
{image['flash']} check. The image passed the E9 structure, CRC, eboot at 0 with
the application at 4096, the unique panel marker and source isolation checks.

- firmware.bin is a combined image of {image['bytes']} bytes. Write it at flash offset 0x0.
- {image['headroom']} bytes remain under the 491520-byte application guard.
- SHA-256 {image['sha256']}
- {ram}
- {flash}
- The source selection per env is {image['sources']}.
- The mfdig_poc demo still rebuilds to the recovery image, SHA-256 {demo['sha256']}.

## Results

{Path('upstream.log').read_text().strip()}
{ctest}

~~~text
{chr(10).join(line for line in panel if not line[:2].isdigit())}
~~~

preview/ holds the native previews, the byte-exact fixtures and previews.json.
These host checks cannot qualify the bench. Not yet verified on hardware:
- loop and paint timing, UART buffering at line rate and free heap;
- encoder feel and direction, and readability on the LCD;
- every exchange with a real supervisor.

## Tool versions

~~~text
{chr(10).join(tools)}
{packages}
~~~

## Rebuild

~~~sh
python3 {ROOT}/tools/export_panel.py {sha}
~~~

The exporter ran the following commands from a temporary directory, changing
into src after cloning. Repeats use a fresh sibling evidence directory.

~~~sh
{chr(10).join(commands[:1]+['cd src']+commands[1:])}
~~~

Verify from this evidence directory with `sha256sum -c SHA256SUMS`.
""")
files = sorted(str(p.relative_to(dest)) for p in dest.rglob("*") if p.is_file())
with open("SHA256SUMS", "w") as sums:
    subprocess.run(["sha256sum", *files], stdout=sums, check=True)
subprocess.run(["sha256sum", "--quiet", "-c", "SHA256SUMS"], check=True)
print(dest)
