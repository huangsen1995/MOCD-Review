"""Use fresh output directories. Never overwrite the archived measurements."""
import os,sys,subprocess,importlib.metadata as md,shutil,datetime,json,hashlib
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
os.chdir(ROOT)
E=ROOT/'Experiments'
W=ROOT/'.work'
from paths import LINUX, BIN, CLI, tool
PY=Path(sys.executable)
mode=sys.argv[1]
if not __debug__ or os.getenv('PYTHONOPTIMIZE'):raise SystemExit('Use Python without -O for validation.')
if sys.platform not in ('win32','linux') or sys.maxsize<=2**32:raise SystemExit('Windows or Linux x64 required.')
def call(*args,**kwargs):
    print('+',*(str(x) for x in args),flush=True)
    subprocess.run([str(x) for x in args],check=True,**kwargs)
def python(script,*args):call(PY,'-B',E/script,*args)
os.environ.update(PYTHONUTF8='1',PYTHONDONTWRITEBYTECODE='1',PYTHONNOUSERSITE='1')
if mode not in ('build','studio','run','validate','plot'):raise SystemExit('Unknown mode')
W.mkdir(exist_ok=True)
if mode not in ('studio','build'):
    versions=(E/'requirements.txt').read_text('ascii').splitlines()
    try:ready=all(md.version(line.split('==')[0])==line.split('==')[1] for line in versions)
    except md.PackageNotFoundError:ready=False
    if not ready:
        py=W/('linux/venv/bin/python' if LINUX else 'venv/Scripts/python.exe')
        if not py.is_file():call(PY,'-m','venv',py.parent.parent)
        if PY.absolute()==py.absolute():raise RuntimeError('Incomplete private environment. Repair .work/venv or use MOCD_PYTHON.')
        call(py,'-m','pip','install','--disable-pip-version-check','--only-binary=:all:','-r',E/'requirements.txt')
        call(py,'-B',__file__,*sys.argv[1:])
        sys.exit(0)
def validate_snapshot():
    for row in (ROOT/'Results/SHA256SUMS').read_text('utf8').splitlines():
        digest,name=row.split('  ',1)
        if hashlib.sha256((ROOT/'Results'/name).read_bytes()).hexdigest()!=digest:raise ValueError('Snapshot mismatch: '+name)
if LINUX and mode!='plot':
    call(PY,'-B',ROOT/'Baselines/fetch.py','--sources-only')
    manifest=W/'linux/prebuilt.json'
    if manifest.exists() and mode not in ('studio','build'):
        for name,digest in json.loads(manifest.read_text('utf8')).items():
            if hashlib.sha256((ROOT/name).read_bytes()).hexdigest()!=digest:
                raise ValueError('Linux package modified. Rebuild with ./mocd.sh build: '+name)
    else:
        call('bash','Linux/build.sh','mocd' if mode=='studio' else 'all')
    if mode in ('studio','build'):sys.exit(0)
elif mode!='plot':
    call(PY,'-B',ROOT/'Baselines/fetch.py',*(['--native-only'] if mode=='studio' else []))
    if mode in ['studio','build'] or not (W/'prebuilt.json').exists():
        # Always recompile a source checkout. Only the verified experiment bundle ships executables.
        call('cmd.exe','/d','/c','Experiments\\compile.cmd',mode)
        if mode in ('studio','build'):sys.exit(0)
    else:
        for name,digest in json.loads((W/'prebuilt.json').read_text('utf8')).items():
            if hashlib.sha256((ROOT/name).read_bytes()).hexdigest()!=digest:
                raise ValueError('Prebuilt input changed. Run build.cmd from a source checkout: '+name)
validate_snapshot()
out=ROOT/'Reproduced'/(mode+'-'+datetime.datetime.now().strftime('%Y%m%d-%H%M%S-%f'))
out.mkdir(parents=True)
os.environ['BM_OUT']=str(out)
os.environ['PATH']=str(BIN)+os.pathsep+os.environ['PATH']
os.environ['MOCD_SEED']=str(int(sys.argv[2]) if len(sys.argv)>2 else 20261231)
if mode=='plot':
    for directory,name in [('RawData','runs.csv'),('Runtime','逐例耗时_ms.csv'),('Figures','panels.json')]:
        shutil.copyfile(ROOT/'Results'/directory/name,out/name)
    shutil.copyfile(ROOT/'Results/Figures/MOCD_运行时间散点图_可编辑版.pptx',out/'MOCD_运行时间散点图_可编辑版.pptx')
else:
    python('prepare.py')
if mode=='run':
    python('benchmark.py')
    python('summarize.py')
if mode in ['run','plot']:
    python('plot.py')
    python('verify_plot.py',*(['--svg-only'] if mode=='run' else []))
if mode in ['run','validate']:
    for name,params in [(tool('check'),[]),(tool('proof_test'),[]),(CLI,['all'])]:
        with (out/(name.stem+'.log')).open('wb') as f:
            call(name,*params,cwd=out,stdout=f,stderr=subprocess.STDOUT)
    python('validate.py')
print('Verified outputs:',out)
