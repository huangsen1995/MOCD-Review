"""Serial in-process benchmark of the six implementations on Windows or Linux."""
import os,sys,json,time,csv,random,ctypes as ct,gc,platform,statistics as stats,textwrap
from pathlib import Path
from types import SimpleNamespace as NS
from array import array
import psutil
for k in ['OMP_NUM_THREADS','MKL_NUM_THREADS','OPENBLAS_NUM_THREADS','NUMEXPR_NUM_THREADS']:os.environ[k]='1'
sys.dont_write_bytecode=True
B=Path(__file__).resolve().parent
ROOT=B.parent
os.chdir(ROOT)
S=ROOT/'Baselines'
REFERENCE=json.loads((ROOT/'Benchmarks/GroundTruth/reference.json').read_text('utf8'))
M=ROOT/'MOCD'
OUT=Path(os.getenv('BM_OUT',B.parent/'.work/latest'))
sys.path[:0]=[str(S/'CFaults'),str(S/'mbd-mobs/src/dc')]
import oracle as cf,compute_cartesian_product_MCSes as sn,dc
from pysat.formula import WCNF
from pysat.examples.rc2 import RC2Stratified
import pysat
from paths import LINUX, COMPARE
if not LINUX:
    dll_dirs=[os.add_dll_directory(str(M/'ThirdParty'/s)) for s in ('libclang','z3-solver')]
dll=ct.CDLL(str(COMPARE))
dll.prepare_model.argtypes=[ct.c_char_p,ct.c_char_p];dll.prepare_model.restype=ct.c_char_p
dll.measure.argtypes=[ct.c_int,ct.POINTER(ct.c_longlong),ct.POINTER(ct.c_int),ct.c_int];dll.measure.restype=ct.c_char_p
packet=(ct.c_int*65000)()
ns=(ct.c_longlong*10)()
clock=time.perf_counter_ns
methods=['MOCD','CFaults','HSD','BugAssist','SNIPER','DC']
def nop(*a,**kw):pass
cf.print=sn.print=nop
sn.args=NS(d='results',map_stu_insts='mapping',verbose=False)
sn.load_dict=lambda key:sn.mem[key]
sn.save_dict=lambda data,key:sn.mem.__setitem__(key,data)
# Preserve the upstream DC loop and exact default settings, excluding argument and file parsing.
dc_body=Path(dc.__file__).read_text('utf8')
dc_body=dc_body[dc_body.index('        # list of lists of individual diagnoses'):].replace('o.split()[1:-1]','o').replace('wcnf_o.append([int(l)])','wcnf_o.append([l])')
exec('def dc_core(wcnf,mobs,mcsls=LBX,to_enum=0,improved=False,solver="g3",verbose=0):\n'+textwrap.indent(textwrap.dedent(dc_body),'    ')+'\n    return rdiags\n',dc.__dict__)
dc.print=nop
def sets(v):return {frozenset(map(int,d)) for d in v}
def pin():
    # Select one allowed logical processor in the highest advertised efficiency class.
    usable=psutil.Process().cpu_affinity()
    if LINUX:
        cpu=usable[len(usable)//2]
        psutil.Process().cpu_affinity([cpu])
        return cpu
    try:
        f=ct.windll.kernel32.GetSystemCpuSetInformation
        size=ct.c_uint(0)
        f(None,0,ct.byref(size),None,0)
        data=ct.create_string_buffer(size.value)
        if not f(data,size,ct.byref(size),None,0):raise RuntimeError()
        b=data.raw; i=0;cpus={}
        while i+24<=len(b):
            step=int.from_bytes(b[i:i+4],'little')
            if step<24:break
            if b[i+4:i+8]==bytes(4) and b[i+12:i+14]==bytes(2) and b[i+14] in usable:cpus[b[i+14]]=b[i+18]
            i+=step
        usable=[x for x in cpus if cpus[x]==max(cpus.values())] or usable
    except Exception:pass
    cpu=usable[len(usable)//2]
    psutil.Process().cpu_affinity([cpu]);return cpu
def prepare(idx):
    p=ROOT/'.work/cases'/f'{idx:03d}'
    info=json.loads((p/'case.json').read_text('utf8'))
    contents=(p/'program.txt').read_text('utf8')
    source=contents.splitlines()
    rows=(p/'tests.txt').read_text('utf8').splitlines()
    failed=[r for r,t in zip(rows,info['tests'],strict=True) if t['failed']]
    err=dll.prepare_model(contents.encode(),'\n'.join(failed).encode())
    if err:raise RuntimeError(err.decode())
    components=info['components'];n=len(components)
    expected={k:sets(v) for k,v in REFERENCE[f'{idx:03d}']['solutions'].items()}
    mapping={k:(v['line']+1,1,[source[v['line']-1].strip()]) for k,v in components.items()}
    meta={k:["'"+k+"'"] for k in components}
    original=WCNF(from_file=str(p/'model.wcnf'),comment_lead=['c','o'])
    obs=[list(map(int,s.split()[1:-1])) for s in original.comments if s.startswith('o ')]
    assert len(obs)==len(failed) and original.soft==[[j] for j in range(1,n+1)]
    ints=array('i',[n,original.nv,len(original.hard),len(obs)])
    for cl in original.hard+obs:ints.extend(cl);ints.append(0)
    return NS(idx=idx,title=info['name'],obs=obs,n=n,nv=original.nv,nt=len(rows),expected=expected,meta=meta,mapping=mapping,check=ints.tobytes())
def unpack(x):
    # Only bridge marshalling is off-clock. Use this call's freshly generated clauses.
    b=ct.string_at(packet,ns[2]*4)
    if b!=x.check:raise AssertionError(('different CNF/observations',x.idx,len(b),len(x.check)))
    values=array('i');values.frombytes(b)
    v=values.tolist();beg=4;rows=[]
    for _ in range(v[2]+v[3]):
        end=v.index(0,beg)
        rows.append(v[beg:end]); beg=end+1
    return rows[:v[2]],rows[v[2]:]
def new_wcnf(x,clauses,obs):
    w=WCNF()
    w.soft=[[i] for i in range(1,x.n+1)]
    w.wght=[1]*x.n;w.topw=x.n+1;w.nv=x.nv
    if not obs:w.hard=clauses.copy();return w
    step=x.nv-x.n
    for j,test in enumerate(obs):
        delta=step*j
        if not delta:w.hard.extend(clauses)
        else:w.hard.extend([[v if abs(v)<=x.n else v+delta if v>0 else v-delta for v in cl] for cl in clauses])
        w.hard.extend([[v+delta if v>0 else v-delta] for v in test])
    w.nv+=delta
    return w
def solve_py(name,x,clauses,obs):
    if name=='DC':
        w=new_wcnf(x,clauses,[])
        # The input list is available as integers, no text formatting or tokenization in time.
        return dc.dc_core(w,obs)
    cf.args=NS(verbose=False,bug_assist=name=='BugAssist',sniper=name=='SNIPER')
    cf.stu_id='case'
    cf.map_stmts=x.mapping
    cf.lits_per_lines=x.meta
    soft=NS(soft_vars=list(range(1,x.n+1)))
    ans={}
    if name=='CFaults':
        w=new_wcnf(x,clauses,obs)
        with RC2Stratified(w) as rc2:
            rc2.hard=False
            cf.enumerate_MaxSATsolutions(w,soft,rc2,ans,False,False)
    else:
        for j,t in enumerate(obs):
            w=new_wcnf(x,clauses,[t])
            with RC2Stratified(w) as rc2:
                rc2.hard=False
                cf.enumerate_MCSes(w,soft,rc2,ans,str(j+1))
        if name=='SNIPER':
            sn.mem={'mapping':x.mapping,'results':ans}
            sn.compute_cartesian_prod_MCSes()
            sn.mem=None
    return ans['case']
def run(x,name):
    # Both C++ backends generate diagnosis lists in memory inside the timer.
    for j in range(10):ns[j]=0
    what=13 if name=='MOCD' else 1 if name=='HSD' else 2
    text=dll.measure(what,ns,packet,len(packet))
    if text.startswith(b'ERROR'):raise RuntimeError(text.decode())
    t1,t2=ns[0],ns[1]
    if what!=13:clauses,obs=unpack(x)
    if what!=2:
        groups=[line.split()[2:-1] for line in text.decode().splitlines() if line.startswith('c D:')]
        answer=sets(groups)
        assert len(answer)==len(groups)
    else:
        t=clock(); raw=solve_py(name,x,clauses,obs); t2=clock()-t
        if name=='DC':answer=sets(raw)
        elif name=='CFaults':answer=sets(v['lines'] for v in raw)
        elif name=='SNIPER':answer=sets([j for j,it in v['key']] for v in raw['top_choice'])
        else:answer=sets([j for j,it in v[1]] for v in raw['top_choice'])
    if answer!=x.expected[name] or not answer or min(t1,t2)<=0:raise AssertionError((name,x.idx,answer,x.expected[name]))
    return t1,t2,len(answer),json.dumps(sorted(sorted(d) for d in answer),separators=(',',':'))
if __name__=='__main__':
    core=pin()
    seed=int(os.getenv('MOCD_SEED','20261231'))
    OUT.mkdir(parents=True,exist_ok=True)
    print('pinned',core,'PySAT',pysat.__version__,flush=True)
    quick=len(sys.argv)>1
    ids=[int(j) for j in sys.argv[1:]] if quick else list(range(1,221))
    rawpath=OUT/('pilot.csv' if quick else 'runs.csv')
    rng=random.Random(seed)
    start=clock()
    if not quick:
        (OUT/'environment.json').write_text(json.dumps(dict(processor=platform.processor(),python=sys.version,platform=platform.platform(),affinity=core,seed=seed,mocd='MOCD_Shared',format_cpp=True,pysat=pysat.__version__,clock=str(time.get_clock_info('perf_counter'))),indent=2),'utf8')
    with rawpath.open('w',encoding='utf-8-sig',newline='') as file:
        w=csv.writer(file); w.writerow(['case','title','tests','failed','round','sequence','method','model_ns','diagnose_ns','total_ns','groups','matches_reference_output','diagnoses','shared','queries','conflicts','passes','decisions','projected','gates'])
        gc.disable()
        for r in range(2 if quick else 6):
            rng.shuffle(ids); elapsed=clock()
            for pos,i in enumerate(ids):
                x=prepare(i);seq=methods.copy();rng.shuffle(seq)
                for order,name in enumerate(seq,1):
                    a,b,n,diag=run(x,name)
                    w.writerow([i,x.title,x.nt,len(x.obs),r,order,name,a,b,a+b,n,1,diag,*ns[3:]])
                    if quick:print(r,i,name,round(a/1e6,4),round(b/1e6,4),n,flush=True)
                file.flush()
                if pos%10==9:gc.collect()
                if (pos+1)%55==0:print('round',r,'case',pos+1,'time',round((clock()-elapsed)/1e9,1),flush=True)
    print('verified',len(ids),'cases; elapsed',round((clock()-start)/1e9,2))
