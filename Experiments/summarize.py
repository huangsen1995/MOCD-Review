from pathlib import Path
import json, csv, collections, statistics as st, math, hashlib
B=Path(__file__).resolve().parent
import os
D=Path(os.getenv('BM_OUT',B.parent/'.work/latest'))
a=['MOCD','CFaults','HSD','BugAssist','SNIPER','DC']
REFERENCE=json.loads((B.parent/'Benchmarks/GroundTruth/reference.json').read_text('utf8'))
rows=list(csv.DictReader((D/'runs.csv').open(encoding='utf-8-sig')))
assert len(rows)==6*220*6,len(rows)
data=collections.defaultdict(dict)
seq=collections.defaultdict(list)
for row in rows:
    i,name,r=int(row['case']),row['method'],int(row['round'])
    assert 1<=i<=220 and name in a and r in range(6)
    assert row['matches_reference_output']=='1' and int(row['groups'])>0
    assert int(row['model_ns'])+int(row['diagnose_ns'])==int(row['total_ns'])>0
    assert min(int(row['model_ns']),int(row['diagnose_ns']))>0
    assert r not in data[i,name]
    data[i,name][r]=row
    seq[i,r].append(int(row['sequence']))
assert all(sorted(s)==[1,2,3,4,5,6] for s in seq.values())
def csvout(filename,header,body):
    with (D/filename).open('w',encoding='utf-8-sig',newline='') as f:
        w=csv.writer(f);w.writerow(header);w.writerows(body)
def ms(v):return f'{v/1e6:.6f}'
values={m:[] for m in a};compact=[];spread=[]
for i in range(1,221):
    meta=json.loads((B.parent/'.work/cases'/f'{i:03d}'/'case.json').read_text('utf8'))
    title=meta['name']; nf=sum(t['failed'] for t in meta['tests'])
    ref=REFERENCE[f'{i:03d}']['solutions']
    for m in a:
        s=data[i,m]
        assert sorted(s)==list(range(6))
        expected=len(ref[m])
        assert all((z['title'],int(z['tests']),int(z['failed']),int(z['groups']))==(title,len(meta['tests']),nf,expected) for z in s.values())
        times=[int(s[j]['total_ns']) for j in range(1,6)]
        med=st.median(times)
        values[m].append(med)
        spread.append([i,title,m,*map(ms,times),ms(med),ms(st.median(abs(t-med) for t in times)),expected])
    compact.append([i,title,len(meta['tests']),nf]+[ms(values[m][-1]) for m in a]+[f"{values['MOCD'][-1]/values[m][-1]:.6f}" for m in a[1:]])
assert sum(r[2] for r in compact)==1318 and sum(r[3] for r in compact)==618
csvout('逐例耗时_ms.csv',['编号','程序','测试数','失败数']+[m+' (ms)' for m in a]+['MOCD耗时/'+m+'耗时' for m in a[1:]],compact)
csvout('五轮计时_ms.csv',['编号','程序','方法','第1次','第2次','第3次','第4次','第5次','中位数','中位绝对偏差','去重候选数'],spread)
norm=lambda f:tuple(sorted(tuple(sorted(map(int,d))) for d in f))
checks=[]
groups=collections.Counter()
same=collections.Counter()
for i in range(1,221):
    ref=REFERENCE[f'{i:03d}']['solutions']
    truth=norm(ref['MOCD'])
    for m in a:
        obs=data[i,m]
        results=[norm(json.loads(z['diagnoses'])) for z in obs.values()]
        assert len(set(results))==1
        fam=results[0]
        assert len(set(fam))==len(fam)==int(obs[1]['groups'])
        if m in ('MOCD','HSD','DC'):assert fam==truth
        if m!='MOCD':assert fam==norm(ref[m])
        else:assert all(z['shared']=='1' for z in obs.values())
        groups[m]+=len(fam);same[m]+=int(fam==truth)
        checks.append([i,obs[1]['title'],m,len(fam),'是' if fam==truth else '否','是',json.dumps(fam)])
csvout('诊断核对.csv',['编号','程序','方法','候选组数','与独立极小诊断集合一致','六轮输出稳定','候选组件集合'],checks)
summ=[]
res={}
for m,x in values.items():
    base=values['MOCD']
    win,even,loss=[sum(u<v for u,v in zip(base,x)),sum(u==v for u,v in zip(base,x)),sum(u>v for u,v in zip(base,x))]
    r=dict(total_ms=sum(x)/1e6,mean_ms=st.mean(x)/1e6,median_ms=st.median(x)/1e6,
           min_ms=min(x)/1e6,max_ms=max(x)/1e6,relative=sum(x)/sum(base),
           mocd_wins=win,ties=even,baseline_wins=loss,same_sets=same[m],candidates=groups[m],
           model_ms=sum(st.median(int(data[i,m][j]['model_ns']) for j in range(1,6)) for i in range(1,221))/1e6,
           solve_ms=sum(st.median(int(data[i,m][j]['diagnose_ns']) for j in range(1,6)) for i in range(1,221))/1e6)
    res[m]=r
    summ.append([m,220,ms(sum(x)),ms(st.mean(x)),ms(st.median(x)),ms(min(x)),ms(max(x)),f"{r['relative']:.5f}",*([win,even,loss] if m!='MOCD' else ['—']*3),same[m],groups[m]])
    print(*summ[-1])
csvout('运行时间汇总.csv',['算法','程序数','总耗时_ms','单例平均_ms','单例中位数_ms','最短_ms','最长_ms','总耗时除以MOCD总耗时','MOCD更快','平局','对比算法更快','与极小诊断集合相同的程序数','候选组数之和'],summ)
assert groups['MOCD']==594
(D/'summary.json').write_text(json.dumps(res,ensure_ascii=False,indent=2),'utf8')
print('runs SHA256',hashlib.sha256((D/'runs.csv').read_bytes()).hexdigest())
colors=['7546C6','B84478','B57306','268146','5153B9']
panels=[]
# Preserve the published axes when possible. Expand them for faster or slower hosts.
lo,hi=.02,10
while min(min(x) for x in values.values())/1e6<=lo: lo/=10
while max(max(x) for x in values.values())/1e6>=hi: hi*=10
for j,name in enumerate(a[1:]):
    x=94+(j if j<3 else j-3+0.5)*358;y=54+336*(j//3);w=289;h=255
    pts=[]
    for X,Y in zip(values['MOCD'],values[name]):
        def frac(n):return math.log(n/1e6/lo)/math.log(hi/lo)
        assert 0<frac(X)<1 and 0<frac(Y)<1
        pts.append([x+w*frac(X),y+h*(1-frac(Y))])
    panels.append(dict(limits=[lo,hi],x=x,y=y,w=w,h=h,name=name,color=colors[j],pts=pts))
(D/'panels.json').write_text(json.dumps(panels),'utf8')
