#!/usr/bin/env python3
"""Build Dragonfly in Ubuntu. No device is accessed."""
import argparse
import datetime
import hashlib
import os
from pathlib import Path
import platform
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parent
SOURCE = ROOT
PACKAGES = ("build-essential", "git", "curl", "ca-certificates", "tar", "xz-utils", "libfribidi0")
ID_PREFIX = "FM-1_41"
SCREENSHOT = Path("lcd/lcd-live.png")
# Three files from the AC79 SDK revision in fm1-base's tools/toolchain.lock.
# Enforce the reference SHA-256s in tools/build.py before passing --sdk.
SDK_REV = "d179b4484759423312073f5fbb232501aa491047"
SDK_FILES = {
    "uboot.boot": "4e3b4c220dc96641cb5a723f41e68ce41d5261ae9434bb33fbd7f2c59976ded4",
    "cfg_tool.bin": "276579954f076886a6a7694f65dc71c034a63a2c204b76749065c0ac7b010d1b",
    "cfg/eq_cfg_hw.bin": "41167491bffed4651750719c973d2758adeb9021a5670d02d6a53c85ed80ea7d",
}
# Use the pinned project's file parser in its own venv. No MIDI backend is started.
CHECK_PACKAGE = """
from pathlib import Path
import sys
sys.path.insert(0, str(Path('.build/fm1-base/tools').resolve()))
from fm1_install import load_package, LOADER_MARK
product, image, digest = load_package(sys.argv[1], force=False)
if product != sys.argv[2]:
    raise SystemExit(f'Unexpected Dragonfly package ID {product!r}, expected {sys.argv[2]!r}')
if LOADER_MARK not in image:
    raise SystemExit('Missing update loader')
print('Checked package ID', product, 'and loader marker. SHA-256', digest.hex())
"""


def release_version(value):
    if not re.fullmatch(r"(?:0|[1-9][0-9]?)(?:\.(?:0|[1-9][0-9]?)){2}", value):
        raise argparse.ArgumentTypeError("use X.Y.Z with each number between 0 and 99, e.g. 1.0.0")
    return value


def package_spec(release):
    """Independently predict the pinned builder's filename and product ID."""
    if release is None:
        return "dragonfly.fwsc", ID_PREFIX + "00"
    suffix = "".join(part.zfill(2) for part in release.split("."))
    return f"dragonfly-{release}.fwsc", ID_PREFIX + suffix


def prepare(source, work):
    """Stage source files and the listing image. Never copy a compiler or build output."""
    for subdir in ("src", "tests", "tools", "web"):
        (work / subdir).mkdir()
        for item in (source / subdir).iterdir():
            if item.is_file() and item.suffix in (".js", ".html", ".c", ".h", ".py", ".tsv", ".toml"):
                (work / subdir / item.name).write_bytes(item.read_bytes().replace(b"\r\n", b"\n"))
    shutil.copyfile(source / "banks.json", work / "banks.json")
    # fm1-base resolves screenshots relative to its app directory, here src/.
    shot = work / "src" / SCREENSHOT
    shot.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(source / SCREENSHOT, shot)
    script = (source / "mac-build.sh").read_bytes().replace(b"\r\n", b"\n")
    (work / "mac-build.sh").write_bytes(script)
    pin = re.search(rb"^pin=([0-9a-f]{40})$", script, re.M)
    if not pin or not (work / "src/fm1.toml").is_file():
        raise RuntimeError("Cannot identify the Dragonfly source tree and fm1-base revision.")
    return pin[1].decode("ascii")


def run(args, cwd, log):
    # Capture command output only. sudo reads passwords separately from /dev/tty.
    env = os.environ.copy()
    for key in ("AC79_SDK", "JIELI_TOOLCHAIN", "JIELI_DOCKER", "ZIG", "UV_PROJECT_ENVIRONMENT",
                "UV_SYNC_ARGS", "VIRTUAL_ENV", "FM1_READER", "PYTHONPATH", "PYTHONHOME", "CC"):
        env.pop(key, None)
    env.update(PYTHONUNBUFFERED="1", GIT_TERMINAL_PROMPT="0")
    with subprocess.Popen(args, cwd=cwd, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                          text=True, errors="replace") as proc:
        for line in proc.stdout:
            log(line.rstrip("\n"))
        if proc.wait():
            raise RuntimeError(f"{args[0]} failed (exit {proc.returncode}). See the output above.")


def prerequisites(work, log):
    missing = []
    for pkg in PACKAGES:
        check = subprocess.run(["dpkg-query", "-s", pkg], capture_output=True, text=True)
        if check.returncode or not re.search(r"^Status: \S+ ok installed$", check.stdout, re.M):
            missing.append(pkg)
    if not missing:
        return
    log("Missing Ubuntu packages: " + " ".join(missing))
    if input("Install these build dependencies using sudo apt-get? [y/N] ").strip().lower() not in ("y", "yes"):
        raise RuntimeError("Stopped before installing dependencies. Rerun when ready.")
    log("Ubuntu may ask for your Ubuntu password. Typing it shows no characters.")
    run(["sudo", "apt-get", "update"], work, log)
    run(["sudo", "apt-get", "install", "-y", "--no-install-recommends", "--no-remove", *missing], work, log)


def stage_sdk(work, log):
    """Use local verified copies, with a pinned public mirror for clean installs."""
    sdk = work / "ac79"
    for name, expected in SDK_FILES.items():
        src = ROOT / ".dragonfly-cache" / SDK_REV / name
        dest = sdk / "cpu/wl82/tools" / name
        dest.parent.mkdir(parents=True, exist_ok=True)
        if src.is_file():
            shutil.copyfile(src, dest)
        else:
            url = ("https://raw.githubusercontent.com/amitv87/fw-AC79_AIoT_SDK/"
                   + SDK_REV + "/cpu/wl82/tools/" + name)
            run(["curl", "--proto", "=https", "--tlsv1.2", "--fail", "--location",
                 "--retry", "2", "--max-time", "90", "--output", str(dest), url], work, log)
        if hashlib.sha256(dest.read_bytes()).hexdigest() != expected:
            raise RuntimeError(f"AC79 SDK checksum mismatch for {name}. Stopped before compilation.")
        log("Verified AC79 SDK file " + name)
    return sdk


def save_metadata(app, out):
    """Keep the exact generated metadata and screen-reader dictionary after cleanup."""
    words = list((app / "web/words").glob("*.json"))
    if len(words) != 1 or words[0].stem != hashlib.sha256(words[0].read_bytes()).hexdigest()[:10]:
        raise RuntimeError("Missing or inconsistent screen-reader dictionary.")
    for source, relative in ((app / "build/firmware.json", Path("firmware.json")),
                             (app / SCREENSHOT, SCREENSHOT),
                             (words[0], words[0].relative_to(app))):
        target = out / relative
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(source, target)


def publish(package, out):
    """Keep an incomplete transfer out of the .fwsc file list."""
    if not package.is_file() or package.stat().st_size == 0:
        raise RuntimeError("No firmware file was built.")
    digest = hashlib.sha256(package.read_bytes()).hexdigest()
    target = out / package.name
    partial = target.with_suffix(".part")
    shutil.copyfile(package, partial)
    if hashlib.sha256(partial.read_bytes()).hexdigest() != digest:
        raise RuntimeError("The Windows copy did not match the Linux build.")
    (out / (package.name + ".sha256")).write_text(f"{digest}  {package.name}\n", encoding="ascii")
    partial.rename(target)
    return target


def build(work, out, log, release=None):
    pin = prepare(SOURCE, work)
    filename, product = package_spec(release)
    log(f"Building Dragonfly - by GMK {release or 'DEV'} ({product}) with fm1-base {pin}")
    prerequisites(work, log)
    run(["sh", "mac-build.sh", "check"], work, log)
    # Cache the pinned toolchain on Linux. Firmware always builds in fresh src/build.
    cache = work.parent / pin
    cache.mkdir(exist_ok=True)
    base = cache / "fm1-base"
    if base.is_dir():
        head = subprocess.run(["git", "-C", str(base), "rev-parse", "HEAD"], capture_output=True, text=True)
        if head.returncode or head.stdout.strip() != pin or not (base / "tools/setup_toolchain.sh").is_file():
            saved = cache.rename(work.parent / ("incomplete-" + work.name))
            log("Kept incomplete toolchain in " + str(saved))
            cache.mkdir()
    (work / ".build").symlink_to(cache, target_is_directory=True)
    sdk = stage_sdk(work, log)
    log("Running the synth and panel tests, then building the host and browser versions.")
    run(["sh", "mac-build.sh", "preview"], work, log)
    log("Preparing the JieLi compiler and building the FM-1 package.")
    run(["sh", str(base / "tools/setup_toolchain.sh"), "--only", "jieli"], work, log)
    python = str(base / ".venv/bin/python")
    args = [python, str(base / "tools/build.py"), "src", "--sdk", str(sdk)]
    if release:
        args.extend(["--release", release])
    run(args, work, log)
    log("Checking the file offline. The FM-1 is not accessed.")
    package = work / "src/build" / filename
    run([python, "-c", CHECK_PACKAGE, str(package), product], work, log)
    save_metadata(work / "src", out)
    return publish(package, out)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--release", metavar="X.Y.Z", type=release_version,
                        help="build a versioned firmware release, e.g. 1.0.0 (default: development build)")
    args = parser.parse_args()
    if platform.system() != "Linux" or platform.machine() != "x86_64":
        sys.exit("Run python3 build-dragonfly.py from the repository root in x86-64 Ubuntu or WSL.")
    if os.geteuid() == 0:
        sys.exit("Run as your normal Ubuntu user without sudo. Only apt needs sudo.")
    import fcntl
    root = ROOT / "Dragonfly-builds"
    root.mkdir(exist_ok=True)
    stamp = datetime.datetime.now().strftime("%Y%m%d-%H%M%S-")
    out = Path(tempfile.mkdtemp(dir=root, prefix=stamp))
    logfile = out / "build.log"
    with logfile.open("w", encoding="utf-8") as stream:
        def log(line):
            print(line, flush=True)
            print(line, file=stream, flush=True)

        log("Build log: " + str(logfile))
        try:
            home = Path.home() / ".cache/dragonfly-gmk"
            home.mkdir(mode=0o700, parents=True, exist_ok=True)
            with (home / "build.lock").open("a") as lock:
                try:
                    fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
                except BlockingIOError:
                    raise RuntimeError("A Dragonfly build is already running.")
                with tempfile.TemporaryDirectory(dir=home, prefix="src-") as folder:
                    artifact = build(Path(folder), out, log, args.release)
        except (OSError, RuntimeError, EOFError, KeyboardInterrupt) as error:
            log("BUILD STOPPED. " + (str(error) or "Interrupted."))
            log("Keep the FM-1 disconnected. See " + str(logfile))
            return 1
        log("BUILD PASSED. Firmware: " + str(artifact))
        log("Metadata, screenshot and screen-reader dictionary saved in " + str(out))
        log("No FM-1 was accessed. Check the current firmware and backup before installation.")
        return 0


if __name__ == "__main__":
    sys.exit(main())
