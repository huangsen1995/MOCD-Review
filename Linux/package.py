"""Make a relocatable Linux source and binary distribution from a clean Git checkout."""
import hashlib
import json
from pathlib import Path
import subprocess
import tarfile

ROOT = Path(__file__).resolve().parents[1]
BIN = ROOT / ".work/linux/bin"
PREFIX = "MOCD-Linux-x86_64"


def git(*args):
    return subprocess.check_output(["git", *args], cwd=ROOT)


def package():
    if git("status", "--porcelain", "--untracked-files=no").strip():
        raise SystemExit("Commit source changes before creating a distribution.")
    files = [Path(n.decode()) for n in git("ls-files", "-z").split(b"\0") if n]
    native = [BIN / name for name in ("mocd", "libcompare.so", "check", "proof_test", "export")]
    native.extend(sorted(BIN.glob("libclang.so*")))
    native.extend(sorted(BIN.glob("libz3.so*")))
    manifest = BIN.parent / "prebuilt.json"
    digests = {}
    for path in native + [ROOT / f for f in files if f.parts[0] in ("MOCD", "Experiments", "Linux")]:
        digests[str(path.relative_to(ROOT))] = hashlib.sha256(path.read_bytes()).hexdigest()
    manifest.write_text(json.dumps(digests, indent=2, sort_keys=True) + "\n", "utf8")
    target = BIN.parent / (PREFIX + ".tar.gz")
    with tarfile.open(target, "w:gz", compresslevel=6) as tar:
        for path in [ROOT / f for f in files] + native + [manifest]:
            tar.add(path, arcname=PREFIX + "/" + str(path.relative_to(ROOT)), recursive=False)
    digest = hashlib.sha256(target.read_bytes()).hexdigest()
    target.with_name(target.name + ".sha256").write_text(digest + "  " + target.name + "\n", "ascii")
    print(target.name, digest)


if __name__ == "__main__":
    package()
