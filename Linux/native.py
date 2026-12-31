"""Restore the pinned libclang and Z3 used by both platforms, from Linux wheels."""
import hashlib
from http.client import IncompleteRead
import time
import io
import subprocess
import urllib.request
import zipfile
from pathlib import Path

BIN = Path(__file__).resolve().parents[1] / ".work/linux/bin"
WHEELS = [
    ("libclang.so", "1d/fc/716c1e62e512ef1c160e7984a73a5fc7df45166f2ff3f254e71c58076f7c/"
     "libclang-18.1.1-py2.py3-none-manylinux2010_x86_64.whl",
     "c533091d8a3bbf7460a00cb6c1a71da93bffe148f172c7d03b1c31fbf8aa2a0b"),
    ("libz3.so", "03/53/928b21d33618c86b290408883323dbae27c307951385a634498d3507abbd/"
     "z3_solver-4.13.4.0-py3-none-manylinux_2_17_x86_64.manylinux2014_x86_64.whl",
     "2fb8a857adf1064f89581c424fd729ee3e8bad95f4ebf0fb4c1210f65b831f37"),
]


def restore(name, path, checksum):
    cache = BIN.parent / path.split("/")[-1]
    if not cache.is_file() or hashlib.sha256(cache.read_bytes()).hexdigest() != checksum:
        print("Downloading", name, flush=True)
        for attempt in range(3):
            try:
                with urllib.request.urlopen("https://files.pythonhosted.org/packages/" + path, timeout=120) as r:
                    data = r.read()
                break
            except (OSError, IncompleteRead):
                if attempt == 2:
                    raise
                time.sleep(2 ** attempt)
        if hashlib.sha256(data).hexdigest() != checksum:
            raise ValueError("Unexpected wheel checksum for " + name)
        cache.write_bytes(data)
    with zipfile.ZipFile(io.BytesIO(cache.read_bytes())) as wheel:
        member, = [x for x in wheel.namelist() if x.endswith("/" + name)]
        library = wheel.read(member)
    dest = BIN / name
    if not dest.exists() or dest.read_bytes() != library:
        tmp = dest.with_suffix(".tmp")
        tmp.write_bytes(library)
        tmp.replace(dest)
    # Wheel filenames can differ from the ELF loader's requested SONAME.
    for line in subprocess.check_output(["readelf", "-d", dest], env={"LC_ALL": "C"}).decode().splitlines():
        if "(SONAME)" in line:
            alias = line.split("[")[1].split("]")[0]
            if alias != name and Path(alias).name == alias:
                (BIN / alias).unlink(missing_ok=True)
                (BIN / alias).symlink_to(name)


if __name__ == "__main__":
    BIN.mkdir(exist_ok=True, parents=True)
    for entry in WHEELS:
        restore(*entry)
