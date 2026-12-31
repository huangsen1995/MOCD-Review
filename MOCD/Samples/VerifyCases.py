"""用已构建的 C++ 引擎检查每对 TXT。用法 python Samples/VerifyCases.py 样例库目录"""
import re,sys,csv,json,subprocess,time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
root=Path(__file__).resolve().parents[1]
folder=Path(sys.argv[1]) if len(sys.argv)>1 else root/'Cases'
exe=root/'bin/x64/Release/MOCD_Algorithm1.exe'
catalog=json.loads((root/'Studio/Cases.json').read_text(encoding='utf-8-sig'))
cases=json.loads((root/'obj/corpus/truth.json').read_text(encoding='utf-8'))
def solve(mode,code,rows):
    protocol=('\n'.join([mode+' cpp 32 5 0.25 0.1 1 1 1 1','-',str(len(rows)),*[' '.join(map(str,row)) for row in rows],code]))
    r=subprocess.run([exe,'--source'],input=protocol.encode(),capture_output=True,timeout=60,check=True)
    a=json.loads(r.stdout)
    if 'error' in a:raise ValueError(a['error'])
    return a
def check(t):
    try:
        f=folder/t['group']
        code=(f/(t['name']+'_程序.txt')).read_text(encoding='utf-8-sig')
        tests=(f/(t['name']+'_测试.txt')).read_text(encoding='utf-8-sig')
        rows=[[int(x) for x in line.replace('->',' ').split()] for line in tests.splitlines()]
        entry=catalog[t['id']-1]
        assert entry['tests']==tests and entry['code']==code and rows==t['rows'],'TXT / built-in mismatch'
        answers={mode:solve(mode,code,rows) for mode in ('mocd','alg1','alg2','alg3')}
        for mode,result in answers.items():
            assert result['actual']==list(map(str,t['actual'])),mode+' SSA/native mismatch'
            assert result['seconds1']>0 and result['compressed']==answers['mocd']['compressed']
        a=answers['mocd']
        assert abs(a['secondsMOCD']-sum(a['seconds'+str(k)] for k in [1,2,3]))<1e-7
        assert a['results']==answers['alg2']['results'],'independent vs adaptive'
        assert 'results' not in answers['alg1'] and 'results' not in answers['alg3']
        assert 'plans' in answers['alg3'] and 'seconds3' not in answers['alg2']
        assert all(answers['alg'+k]['seconds'+k]>0 for k in '123')
        assert 0<t['failed']<len(rows) and any([v['id']] in a['results'] for v in a['locations'] if v['line']==t['line']),'missing planted fault'
        return [t['id'],t['name'],len(rows),t['failed'],t['line'],len(a['results']),a['split'],'PASS']
    except Exception as e:
        print('ERROR',t['id'],repr(e),flush=True)
        return [t['id'],t['name'],len(t['rows']),t['failed'],t['line'],'','',repr(e)]
if __name__=='__main__':
    start=time.perf_counter()
    assert len(catalog)==len(cases)==len(set(c['code'] for c in catalog))==220
    log=root/'obj/corpus/check.csv'
    report=[]
    with log.open('w',encoding='utf-8-sig',newline='') as f,ThreadPoolExecutor(max_workers=6) as pool:
        w=csv.writer(f); w.writerow(['编号','名称','测试数','失败数','注入行','诊断数','执行分割分量数','校验'])
        for result in pool.map(check,cases):
            report.append(result)
            w.writerow(result);f.flush()
            if len(report)%25==0:print('tested',len(report),round(time.perf_counter()-start,1),flush=True)
    print('passed',sum(row[-1]=='PASS' for row in report),'of',len(report))
    sys.exit(0 if all(row[-1]=='PASS' for row in report) else 1)
