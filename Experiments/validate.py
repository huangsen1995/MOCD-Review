"""Check the shipping CLI on ALL observations, then enumerate every fault mask independently."""
import csv,json,os,subprocess
from pathlib import Path
from pysat.formula import CNF
from pysat.solvers import Solver
ROOT=Path(__file__).resolve().parents[1]
OUT=Path(os.environ['BM_OUT'])
def read(path):return json.loads(path.read_text('utf8'))
def normalize(items):return sorted(sorted(d) for d in items)
refs=read(ROOT/'Benchmarks/GroundTruth/reference.json')
exe=ROOT/'MOCD/bin/x64/Release/MOCD_Algorithm1.exe'
masks=checks=groups=0
(OUT/'cli').mkdir(parents=True,exist_ok=True)
with (OUT/'validation.csv').open('w',encoding='utf-8-sig',newline='') as f:
    wr=csv.writer(f)
    wr.writerow(['case','tests','masks','checks','minimal','engine','same_projection','same_family'])
    for i in range(1,221):
        case=f'{i:03d}'
        p=ROOT/'.work/cases'/case
        meta=read(p/'case.json')
        ref=refs[case]
        code=(p/'program.txt').read_text('utf8')
        tests=(p/'tests.txt').read_text('utf8').splitlines()
        lang='c' if '_Bool' in code else 'cpp'
        msg='\n'.join([f'mocd {lang} 32 5 0.25 0.1 1 1 1 1','-',str(len(tests)),*tests,code])
        result=subprocess.run([str(exe),'--source'],input=msg.encode('utf8'),cwd=p,capture_output=True,timeout=120,check=True)
        cli=json.loads(result.stdout)
        if 'error' in cli:raise RuntimeError((case,cli['error']))
        for k in ['actual','locations','gates','full']:assert cli[k]==ref[k],(case,k)
        (OUT/'cli'/(case+'.json')).write_bytes(result.stdout)
        obs=[list(map(int,t['obs'].split()[:-1])) for t in meta['tests']]
        n=len(meta['components'])
        feasible=[]
        assert cli['engine']=='shared_projection',case
        with Solver(name='m22',bootstrap_with=CNF(from_file=str(p/'base.cnf')).clauses) as sat:
            for mask in range(1<<n):
                assignment=[j if mask&(1<<(j-1)) else -j for j in range(1,n+1)]
                # Materialize all answers so no observation is skipped.
                truth=all([sat.solve(assumptions=assignment+o) for o in obs])
                projected=all(any(mask&(1<<(j-1)) for j in clause) for clause in cli['conflictClauses'])
                assert truth==projected,(case,mask)
                if truth:feasible.append(mask)
        minimal=[[j+1 for j in range(n) if m&(1<<j)] for m in feasible if not any((s&m)==s and s!=m for s in feasible)]
        result_ids=[[int(v[1:]) for v in d] for d in cli['results']]
        assert normalize(minimal)==normalize(result_ids)==normalize(ref['solutions']['MOCD']),case
        masks+=1<<n
        checks+=len(obs)*(1<<n)
        groups+=len(minimal)
        wr.writerow([case,len(obs),1<<n,len(obs)*(1<<n),len(minimal),cli['engine'],1,1])
        if i%55==0:print(i,'programs verified',flush=True)
assert (masks,checks,groups)==(30760,184432,594)
print('PASS',masks,'fault assignments,',checks,'observation checks,',groups,'minimal diagnoses')
