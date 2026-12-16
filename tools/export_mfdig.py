"""Rebuild a local commit in isolation. Never upload or replace earlier evidence."""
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
os.chdir(ROOT)
ref = sys.argv[1] if len(sys.argv) > 1 else "HEAD"
sha = subprocess.check_output(["git", "rev-parse", "--verify", "--end-of-options",
                               ref+"^{commit}"], text=True).strip()
subprocess.run(["git", "merge-base", "--is-ancestor", BASE, sha], check=True)
dest = ROOT.parent / "evidence" / ("HW1.5-MPSMV2-POC-"+sha[:7])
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
    run("python3 tools/mfdig_host.py", "demo.log")
    for png in Path("build/mfdig").glob("*.png"):
        shutil.copy(png, dest)
    run("python3 -m platformio run -e mfdig_poc", "build.log")
    run("python3 tools/validate_mfdig.py", "image.json")
    shutil.copy(".pio/build/mfdig_poc/firmware.bin", dest)
    shutil.copy("docs/MFDIG.md", dest)

os.chdir(dest)
image = json.loads(Path("image.json").read_text())
build = Path("build.log").read_text()
ram = next(line for line in build.splitlines() if line.startswith("RAM:"))
packages = build.split("PACKAGES:",1)[1].split("LDF:",1)[0].strip()
ctest = next(line for line in Path("host-test-3.log").read_text().splitlines() if "tests passed" in line)
skips = [p.name for p in sorted(dest.glob("host-test-*.log")) if "skipped=" in p.read_text()]
versions = Path("versions.log").read_text()
tools = [line for line in versions.splitlines() if line.startswith(
    ("Python ", "uv ", "cmake version", "g++ ", "PlatformIO Core", "pillow=="))]
Path("README.md").write_text(f"""# HW1.5 Select Mini V2 offline demo

Upstream gadorach/mpsm-display at {BASE}
Local commit {sha}
Target mfdig_poc, ESP8266 Arduino, espressif8266 4.2.1, 26 MHz crystal, 80 MHz CPU.
The generic ESP-01 board banner lists 1 MB. Both image headers passed the
{image['flash']} check. The application passed the E9 structure, CRC,
unique demo marker and source isolation checks.

- firmware.bin is an application image of {image['bytes']} bytes.
- {image['headroom']} bytes remain under the 491520-byte limit.
- SHA-256 {image['sha256']}
- {ram}

## Results

{Path('upstream.log').read_text().strip()}
{ctest}
Upstream logs with skipped cases include {', '.join(skips) or 'none'}.
The printer overlay test requires an existing display_v2 image and skips on a clean build.

~~~text
{Path('demo.log').read_text().strip()}
~~~

The PNGs are 854 x 480 native host rasters. UART timing is simulated.
Turn to select, press to activate. Pause and resume freeze and continue the
local scan. Show fault simulates overheating. Restart demo resets to zero.
All readings are examples. See MFDIG.md for the JOB subset and bench limits.

No hardware accessed. Board revision, connector, power, logic levels, verified
factory backup and recovery remain phase 0 prerequisites. Isolated panel boot,
orientation, physical encoder and UART timing remain unverified.

## Tool versions

~~~text
{chr(10).join(tools)}
{packages}
~~~

## Rebuild

~~~sh
python3 {ROOT}/tools/export_mfdig.py {sha}
~~~

The exporter ran the following commands from a temporary directory, changing
into src after cloning. Repeats use a fresh sibling evidence directory.

~~~sh
{chr(10).join(commands[:1]+['cd src']+commands[1:])}
~~~

Verify from this evidence directory with `sha256sum -c SHA256SUMS`.
""")
files = sorted(p.name for p in dest.iterdir())
with open("SHA256SUMS", "w") as sums:
    subprocess.run(["sha256sum", *files], stdout=sums, check=True)
subprocess.run(["sha256sum", "-c", "SHA256SUMS"], check=True)
print(dest)
