"""Restore the exact files used in the paper. Requires only Python's standard library."""
from pathlib import Path
from urllib.request import urlopen
from http.client import IncompleteRead
import sys, json, hashlib, time, zipfile, io
ROOT = Path(__file__).resolve().parents[1]
MANIFEST = json.loads((ROOT / 'Baselines/sources.json').read_text('utf8'))
def digest(data):
    return hashlib.sha256(data).hexdigest()
def restore(project, item):
    native = 'commit' not in item
    target = (ROOT/'MOCD/ThirdParty' if native else ROOT/'Baselines')/project
    files = item['files']
    if all((target/p).is_file() and digest((target/p).read_bytes())==v for p,v in files.items()):
        print(project, 'verified', flush=True)
        return
    if not native:raise ValueError('Changed or missing vendored sources: '+project)
    for name,expected in files.items():
        already=ROOT/'MOCD/bin/x64/Release'/name
        if native and len(files)==1 and already.is_file() and digest(already.read_bytes())==expected:
            target.mkdir(parents=True,exist_ok=True)
            (target/name).write_bytes(already.read_bytes())
            return
    print('Restoring',project,flush=True)
    for attempt in range(3):
        try:
            with urlopen(item['url'],timeout=90) as stream:
                data=stream.read()
            break
        except (OSError, IncompleteRead):
            if attempt==2:raise
            time.sleep(2**attempt)
    if native and digest(data)!=item['sha256'].lower():
        raise ValueError('Unexpected wheel: '+project)
    with zipfile.ZipFile(io.BytesIO(data)) as z:
        for p,expected in files.items():
            names=[n for n in z.namelist() if (n.endswith('/'+p) if native else n.partition('/')[2]==p)]
            if len(names)!=1:raise ValueError((project,p,names))
            contents=z.read(names[0])
            if digest(contents)!=expected:raise ValueError('Source mismatch: '+p)
            dest=target/p
            if not dest.resolve().is_relative_to(target.resolve()):raise ValueError(p)
            dest.parent.mkdir(parents=True,exist_ok=True)
            dest.write_bytes(contents)
if __name__=='__main__':
    for project,item in MANIFEST.items():
        if '--sources-only' in sys.argv and 'commit' not in item:
            continue
        if '--native-only' not in sys.argv or 'commit' not in item:
            restore(project,item)
