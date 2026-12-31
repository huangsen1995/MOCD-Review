"""Build native WCNF with observations from the unmodified MOCD front end."""
from pathlib import Path
from paths import tool
import json, csv, re, subprocess,sys,os
from concurrent.futures import ThreadPoolExecutor
root=Path(__file__).resolve().parents[1]
os.chdir(root)
src=root/'Benchmarks'
import hashlib
expected=json.loads((src/'GroundTruth/reference.json').read_text('utf8'))
def rows(f):
 with (src/"GroundTruth"/f).open(encoding='utf-8-sig') as fp:return {int(r['编号']):r for r in csv.DictReader(fp)}
ref=rows('参考答案.csv'); checks=rows('核验结果.csv')
def convert(i):
 r=ref[i];p=Path('.work/cases')/f'{i:03d}';p.mkdir(exist_ok=True,parents=True)
 prefix=r['样例']
 text=(src/'Programs'/(prefix+'_程序.txt')).read_text(encoding='utf-8-sig')
 test=(src/'Tests'/(prefix+'_测试.txt')).read_text(encoding='utf-8-sig')
 (p/'program.txt').write_text(text,encoding='utf-8')
 lines=[t.strip() for t in test.splitlines() if t.strip()]
 assert len(lines)==int(r['测试数'])
 tests=[]
 for t in lines:
  left,right=t.split('->')
  tests.append(' '.join(str(int(x)) for x in (left+' '+right).replace(',',' ').split()))
 (p/'tests.txt').write_text('\n'.join(tests)+'\n',encoding='utf-8')
 x=subprocess.run([str(tool('export')),str(p)],capture_output=True,timeout=20)
 if x.returncode: raise RuntimeError(f'case {i}: {x.returncode} {x.stderr.decode("utf8","replace")}')
 loc={}
 for line in (p/'lines.tsv').read_text().splitlines():
  k,c,l=line.split('\t');loc[int(k)]={'id':c,'line':int(l)}
 num=len(loc); assert set(loc)==set(range(1,num+1))
 obs=[]
 for no,t in enumerate((p/'observations.tsv').read_text().splitlines()):
  act,exp,lit=t.split('\t')
  assert int(exp)==int(tests[no].split()[-1])
  obs.append(dict(no=no+1,actual=act,expected=exp,failed=act!=exp,obs=lit))
 fail=[v for v in obs if v['failed']]
 assert len(fail)==int(r['失败数']) and len(obs)==len(lines) and fail, (i,obs)
 h,*cc=(p/'base.cnf').read_text().splitlines()
 nv,nc=map(int,h.split()[2:]); assert nc==len(cc)
 # In MOCD, +b disables a component. Switch its polarity to a "healthy" variable for the solvers.
 with (p/'model.wcnf').open('w',encoding='ascii',newline='\n') as out:
  out.write(f'p wcnf {nv} {nc+num} {num+1}\n')
  for s in cc:
   lits=[int(t) for t in s.split()]
   cl=[-l if 0<abs(l)<=num else l for l in lits]
   out.write(str(num+1)+' '+' '.join(map(str,cl))+'\n')
  for j in range(1,num+1):out.write(f'1 {j} 0\n')
  for t in fail:out.write('o '+t['obs']+'\n')
 if hashlib.sha256((p/'model.wcnf').read_bytes()).hexdigest()!=expected[f'{i:03d}']['wcnf']:raise ValueError(f'Unexpected WCNF in case {i}')
 info=dict(case=i,name=r['样例'],components=loc,tests=obs,nv=nv,nc=nc,reference_line=int(r['故障行']),reference_count=int(checks[i]['诊断数']))
 (p/'case.json').write_text(json.dumps(info,ensure_ascii=False,indent=1),encoding='utf-8')
 return i,len(obs),len(fail),num,nc
if __name__=='__main__':
 ids=[int(s) for s in sys.argv[1:]] or list(ref)
 with ThreadPoolExecutor(6) as tp:
  out=list(tp.map(convert,ids))
 print('programs',len(out),'tests',sum(x[1] for x in out),'failures',sum(x[2] for x in out),'max components',max(x[3] for x in out),'max clauses',max(x[4] for x in out))
