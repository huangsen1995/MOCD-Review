"""生成本地教学样例。只编译本脚本内置的参考程序和变异体，不执行用户导入的文件。
在 VS 2026 x64 Native Tools 命令行下运行 python Samples/GenerateCases.py 输出目录
"""
import sys, json, csv, random, itertools, subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
WORK=ROOT/'obj'/'corpus'
WORK.mkdir(exist_ok=True,parents=True)
programs=[]
groups=['大小比较','区间处理','数值变换','条件运算','逻辑判定','分类计数','几何关系','规则判断','分段计算','顺序与选择','双通道逻辑']
def define(title,name,params,body,oracle,edits):
    fields=params.split()
    header='int '+name+'('+', '.join('int '+f for f in fields)+')'
    code=header+'\n{\n'+'\n'.join('    '+s.replace('@','||') for s in body.replace('||','@').split('|'))+'\n}\n'
    if fields[0]=='check':code=code.replace('int check','bool check').replace('int '+name,'bool '+name)
    assert len(edits)==5
    for idx,(old,new) in enumerate(edits,1):
        assert code.count(old)==1,(name,old,code)
        faulty=code.replace(old,new)
        assert faulty!=code
        line=code[:code.index(old)].count('\n')+1
        programs.append(dict(id=len(programs)+1,group=groups[len(programs)//20],title=title,
          num=idx,fn=name,params=fields,body=code,code=faulty,oracle=oracle,line=line))
# 每个函数只在一个表达式上变异。Python 规格与 C++ 原始实现分别计算理论值。
def extrema(title,fn,x,y,sign,oracle):
    define(title,fn,'a b c',f'int {x} = a;|if (b {sign} {x})|    {x} = b;|if (c {sign} {x})|    {x} = c;|return {x};',oracle,[
      (f'{x} = c;',f'{x} = b;'),(f'{x} = a;',f'{x} = b;'),(f'b {sign} {x}',f'b {y} {x}'),(f'{x} = b;',f'{x} = a;'),(f'c {sign} {x}',f'c {sign} a')])
extrema('三数最大值','max3','max','<','>',max)
extrema('三数最小值','min3','low','>','<',min)
def pick(title,fn,op,inv,oracle):
    define(title,fn,'a b',f'int r = a;|if (b {op} r)|    r = b;|return r;',oracle,[
      ('r = a','r = b'),(f'b {op} r',f'b {inv} r'),('r = b','r = a'),('return r','return a'),('r = a','r = 0')])
pick('两数最大值','larger','>','<',max)
pick('两数最小值','smaller','<','>',min)
# 02
define('限幅至正负十','clamp10','x','int r = x;|if (x < -10)|    r = -10;|if (x > 10)|    r = 10;|return r;',
 lambda x:max(-10,min(x,10)),[('x < -10','x < -11'),('r = -10','r = 10'),('x > 10','x > 11'),('r = 10','r = 9'),('r = x','r = 0')])
define('限制百分数','percent','n','if (n < 0)|    return 0;|if (n > 100)|    return 100;|return n;',
 lambda n:min(100,max(0,n)),[('n < 0','n < -1'),('return 0','return -1'),('n > 100','n > 90'),('return 100','return 99'),('return n;','return n + 1;')])
def predicate(title,fn,args,expr,oracle,alts):
    define(title,fn,args,'return '+expr+';',oracle,[(expr,a) for a in alts])
predicate('闭区间成员','closed','x lo hi','lo <= x && x <= hi',lambda x,l,h:l<=x<=h,[
 'lo < x && x <= hi','lo <= x && x < hi','lo <= x || x <= hi','lo <= x && hi <= x','lo <= hi && x <= hi'])
predicate('半开区间成员','halfopen','x lo hi','lo <= x && x < hi',lambda x,l,h:l<=x<h,[
 'lo < x && x < hi','lo <= x && x <= hi','lo <= x || x < hi','x <= lo && x < hi','lo <= x && hi < x'])
# 03
define('绝对值','absolute','x','int r = x;|if (x < 0)|    r = -x;|return r;',abs,
 [('x < 0','x > 0'),('r = -x','r = x'),('r = x','r = 0'),('r = -x','r = -x - 1'),('x < 0','x < -1')])
define('两数距离','distance','a b','int r = a - b;|if (r < 0)|    r = -r;|return r;',lambda a,b:abs(a-b),
 [('a - b','a + b'),('r < 0','r > 0'),('r = -r','r = r'),('r < 0','r < -1'),('r = -r','r = -a')])
define('符号函数','signOf','x','if (x < 0)|    return -1;|if (x > 0)|    return 1;|return 0;',lambda x:(x>0)-(x<0),
 [('x < 0','x <= 0'),('return -1','return 1'),('x > 0','x >= 0'),('return 1','return 0'),('return 0','return -1')])
define('保留非负部分','positivePart','a','if (a > 0)|    return a;|return 0;',lambda a:max(0,a),
 [('a > 0','a > 1'),('a > 0','a < 0'),('return a','return -a'),('return 0','return a'),('return a','return a + 1')])
# 04
define('条件加减','plusMinus','a b flag','if (flag != 0)|    return a + b;|return a - b;',lambda a,b,f:a+b if f else a-b,
 [('flag != 0','flag > 0'),('a + b','a - b'),('a - b','a + b'),('flag != 0','flag == 0'),('a + b','b + b')])
define('带上限求和','capSum','a b limit','int s = a + b;|if (s > limit)|    s = limit;|return s;',lambda a,b,l:min(a+b,l),
 [('a + b','a - b'),('s > limit','s < limit'),('s = limit','s = b'),('s > limit','a > limit'),('return s','return limit')])
define('非负余额','balance','total used','int left = total - used;|if (left < 0)|    left = 0;|return left;',lambda a,b:max(0,a-b),
 [('total - used','total + used'),('left < 0','left > 0'),('left = 0','left = 1'),('left < 0','left < -1'),('return left','return total')])
define('有向偏移','moveBy','x delta','if (delta < 0)|    return x + delta;|return x - delta;',lambda x,d:x-abs(d),
 [('delta < 0','delta > 0'),('x + delta','x - delta'),('x - delta','x + delta'),('x + delta','x'),('x - delta','delta - x')])
# 05
predicate('严格同号','sameSign','a b','(a > 0 && b > 0) || (a < 0 && b < 0)',lambda a,b:a*b>0,[
 '(a >= 0 && b > 0) || (a < 0 && b < 0)','(a > 0 && b >= 0) || (a < 0 && b < 0)','a > 0 && b > 0','a < 0 && b < 0','(a > 0) == (b > 0)'])
predicate('恰有一个正数','onePositive','a b','(a > 0) != (b > 0)',lambda a,b:(a>0)^(b>0),[
 '(a >= 0) != (b > 0)','(a > 0) != (b >= 0)','a > 0 || b > 0','a > 0 && b > 0','a != b'])
predicate('三数互异','distinct','a b c','a != b && b != c && a != c',lambda a,b,c:len({a,b,c})==3,[
 'a != b && b != c','a != b && a != c','b != c && a != c','a != b || b != c || a != c','a != b && b != c && a == c'])
predicate('多数为正','majority','a b c','(a > 0 && b > 0) || (a > 0 && c > 0) || (b > 0 && c > 0)',lambda *a:sum(x>0 for x in a)>=2,
 ['a > 0 && b > 0','a > 0 && c > 0','b > 0 && c > 0','a > 0 || b > 0 || c > 0','a > 0 && b > 0 && c > 0'])
# 06
def countTask(name,fn,op,inv,oracle):
    define(name,fn,'a b c',f'int n = 0;|if (a {op} 0)|    n = n + 1;|if (b {op} 0)|    n = n + 1;|if (c {op} 0)|    n = n + 1;|return n;',
     oracle,[(f'{k} {op} 0',f'{k} {inv} 0') for k in 'abc']+[(f'b {op} 0',f'a {op} 0'),(f'c {op} 0',f'b {op} 0')])
countTask('正数个数','countPos','>','>=',lambda *a:sum(x>0 for x in a))
countTask('负数个数','countNeg','<','<=',lambda *a:sum(x<0 for x in a))
countTask('零值个数','countZero','==','<=',lambda *a:sum(x==0 for x in a))
define('大小关系编码','compare','x y','if (x < y)|    return -1;|if (x == y)|    return 0;|return 1;',
 lambda x,y:(x>y)-(x<y),[('x < y','x <= y'),('return -1','return 1'),('x == y','x != y'),('return 0','return 1'),('return 1','return 0')])
# 07
define('点所在象限','quadrant','x y','if (x == 0 || y == 0)|    return 0;|if (x > 0) {|    if (y > 0)|        return 1;|    return 4;|}|if (y < 0)|    return 3;|return 2;',
 lambda x,y:0 if not x*y else (1 if x>0 else 2) if y>0 else (4 if x>0 else 3),
 [('x == 0 || y == 0','x == 0 && y == 0'),('x > 0','x < 0'),('y > 0','y < 0'),('return 3','return 4'),('return 2','return 1')])
predicate('矩形内部','inRect','x y','x > -5 && x < 5 && y > -3 && y < 3',lambda x,y:abs(x)<5 and abs(y)<3,[
 'x >= -5 && x < 5 && y > -3 && y < 3','x > -5 && x <= 5 && y > -3 && y < 3','x > -5 && x < 5 && y >= -3 && y < 3','x > -5 && x < 5 && y > -3 && y <= 3','x > -5 && x < 5 && y > -3'])
predicate('三角形判定','triangle','a b c','a + b > c && a + c > b && b + c > a',lambda *s:sum(sorted(s)[:2])>max(s),[
 'a + b >= c && a + c > b && b + c > a','a + b > c && a + c >= b && b + c > a','a + b > c && a + c > b && b + c >= a','a + b > c && b + c > a','a + b > c && a + c > b'])
predicate('点在坐标轴上','onAxis','x y','x == 0 || y == 0',lambda x,y:x*y==0,[
 'x == 0 && y == 0','x == 0','y == 0','x == y','x == 0 || y < 0'])
# 08
define('成绩分档','grade','score','if (score >= 90)|    return 3;|if (score >= 75)|    return 2;|if (score >= 60)|    return 1;|return 0;',
 lambda x:sum(x>=i for i in (60,75,90)),[('>= 90','> 90'),('>= 75','> 75'),('>= 60','> 60'),('return 3','return 2'),('return 0','return 1')])
define('阶梯运费','shipping','weight','if (weight <= 0)|    return 0;|if (weight <= 5)|    return 8;|return weight + 3;',
 lambda x:0 if x<=0 else max(8,x+3),[('<= 0','< 0'),('<= 5','<= 6'),('return 8','return 5'),('weight + 3','weight - 3'),('return 0','return 8')])
define('库存补货量','reorder','stock target','if (stock >= target)|    return 0;|return target - stock;',
 lambda s,t:max(0,t-s),[('stock >= target','stock > 0'),('stock >= target','stock <= target'),('target - stock','target + stock'),('return 0','return 1'),('target - stock','stock - target')])
predicate('双门槛达标','qualify','score hours','score >= 60 && hours >= 8',lambda x,y:x>=60 and y>=8,[
 'score > 60 && hours >= 8','score >= 60 && hours > 8','score >= 60 || hours >= 8','score >= 8 && hours >= 60','score >= 60 && hours <= 8'])
# 09
define('温度分区','temperature','x','if (x < 0)|    return -1;|if (x >= 30)|    return 1;|return 0;',
 lambda x:-1 if x<0 else int(x>=30),[('x < 0','x <= 0'),('x >= 30','x > 30'),('return 1','return 0'),('return -1','return 1'),('return 0','return 1')])
define('零点死区','deadband','x','if (x < -3)|    return x + 3;|if (x > 3)|    return x - 3;|return 0;',
 lambda x:(1 if x>0 else -1)*max(abs(x)-3,0),[('x < -3','x < -4'),('x > 3','x > 4'),('x + 3','x - 3'),('x - 3','x + 3'),('return 0','return x')])
define('朝零移动一步','towardZero','x','if (x > 0)|    return x - 1;|if (x < 0)|    return x + 1;|return 0;',
 lambda x:x-(x>0)+(x<0),[('x > 0','x >= 0'),('x < 0','x <= 0'),('x - 1','x + 1'),('x + 1','x - 1'),('return 0','return 1')])
define('首个非零值','firstNonzero','a b c','if (a != 0)|    return a;|if (b != 0)|    return b;|return c;',
 lambda a,b,c:a or b or c,[('a != 0','a > 0'),('b != 0','b > 0'),('return a','return b'),('return b','return c'),('return c','return a')])
# 10
predicate('非降序判定','ascending','a b c','a <= b && b <= c',lambda *x:list(x)==sorted(x),[
 'a < b && b <= c','a <= b && b < c','a <= b || b <= c','a <= c && b <= c','a <= b && a <= c'])
predicate('严格峰值','peak','a b c','b > a && b > c',lambda a,b,c:b>max(a,c),[
 'b >= a && b > c','b > a && b >= c','b > a || b > c','a > b && b > c','b > a && a > c'])
define('二选一','chooseValue','flag x y','int r = y;|if (flag != 0)|    r = x;|return r;',
 lambda f,x,y:x if f else y,[('r = y','r = x'),('flag != 0','flag == 0'),('flag != 0','flag > 0'),('r = x','r = y'),('return r','return x')])
define('最小值下标','argmin','a b c','if (a <= b && a <= c)|    return 1;|if (b <= c)|    return 2;|return 3;',
 lambda *x:x.index(min(x))+1,[('a <= b','a < b'),('a <= c','a < c'),('b <= c','b < c'),('return 2','return 1'),('return 3','return 2')])


# 11 复核模式取两路信号的比较结果，常规模式单独读取第二路。
# 不同观测可激活不同通道，便于观察算法3何时实际采用分割。
def channels(title,name,combine,gate,left,right):
    parts=[]
    for x,s in [('a','A'),('b','B')]:
        parts.extend([f'bool lo{s} = {x} >= {left};',f'bool hi{s} = {x} <= {right};',
                      f'bool valid{s} = lo{s} && hi{s};',f'bool active{s} = valid{s} && {x} > 3;'])
    parts.append('bool compared = activeA '+combine+' activeB;')
    parts.append('return (check && compared) || (!check && activeB);')
    def goal(check,a,b):
        x=left<=a<=right and a>3
        y=left<=b<=right and b>3
        return gate(x,y) if check else y
    define(title,name,'check a b','|'.join(parts),goal,[
        ('check && compared','check && activeA'),
        ('check && compared','check && activeB'),
        ('!check && activeB','!check && activeA'),
        ('validA && a > 3','validA && a > 4'),
        ('validB && b > 3','validB && b > 4')])
channels('双路差异检测','signalDifference','!=',lambda x,y:x!=y,0,100)
channels('双路一致检测','signalAgreement','==',lambda x,y:x==y,-5,12)
channels('双路同时有效','signalBoth','&&',lambda x,y:x and y,-10,10)
channels('双路任一有效','signalEither','||',lambda x,y:x or y,-3,20)

def pool(k):
    seq=[0,1,-1,2,-2,3,-3,4,-4,5,-5,6,-6,7,8,9,10,11,-10,-11,29,30,31,59,60,61,74,75,76,89,90,91,99,100,101]
    if k==1:return [(x,) for x in seq]
    if k==2:return list(itertools.product(seq,repeat=2))
    return list(itertools.product(seq[:12],repeat=3))+[(3,5,8),(9,6,2),(2,8,6),(7,2,10)]
def generate(dest):
    assert len(programs)==len(set(v['code'] for v in programs))==220
    # 由 MSVC 直接编译脚本生成的参考版与含故障版。两者分别输出，避免用故障版填理论值。
    cpp=['#include <cstdio>','struct Row { int a,b,c; };']
    for n in [1,2,3]:
        cpp.append('Row r%d[]={'%n+','.join('{'+','.join(map(str,(*row,*([0]*(3-n)))))+'}' for row in pool(n))+'};')
    for v in programs:
        i=v['id']
        cpp.append('namespace ref%d {\n'%i+v['body']+'}\nnamespace bad%d {\n'%i+v['code']+'}')
    cpp.append('int main(){')
    for v in programs:
        n=len(v['params']);i=v['id']
        args=','.join(['row.a','row.b','row.c'][:n])
        use=v['fn']+'('+args+')'
        cpp.append('for(auto row:r%d) std::printf("%%d %%d\\n", ref%d::%s,bad%d::%s);'%(n,i,use,i,use))
    cpp.append('}')
    (WORK/'Native.cpp').write_text('\n'.join(cpp),encoding='utf-8')
    subprocess.run(['cl.exe','/nologo','/EHsc','/std:c++17','/utf-8','/Od','/MT','/Fe:Native.exe','Native.cpp'],cwd=WORK,check=True)
    it=iter(subprocess.check_output([str(WORK/'Native.exe')],cwd=WORK,text=True).splitlines())
    catalog=[];answers=[]
    for v in programs:
        i=v['id'];k=len(v['params']);rng=random.Random(i*1381)
        passing=[];failing=[];values={}
        for args in pool(k):
            ok,bad=map(int,next(it).split())
            if v["params"][0]=="check" and args[0] not in (0,1):continue
            assert ok==int(v['oracle'](*args)),(v['title'],args,ok)
            if args in values:continue
            values[args]=(ok,bad)
            (passing if ok==bad else failing).append(args)
        assert passing and failing,(i,v['title'],v['code'])
        if i==1:chosen=[(3,5,8),(9,6,2),(2,8,6),(7,2,10)]
        else:
            # 每套至少一条成功和一条失败，边界值优先。
            def order(rows):
                rng.shuffle(rows)
                rows.sort(key=lambda a:sum(abs(x) for x in a)+rng.random()*10)
            order(passing);order(failing)
            chosen=failing[:3]+passing[:3]
            for row in failing[3:]+passing[3:]:
                if len(chosen)>=6:break
                chosen.append(row)
            rng.shuffle(chosen)
        assert len(chosen)==(4 if i==1 else 6)
        name='%03d_%s'%(i,v['title']);group='%02d_%s'%((i-1)//20+1,v['group'])
        rows=[[*args,values[args][0]] for args in chosen]
        tests='\n'.join(' '.join(map(str,r[:-1]))+' -> '+str(r[-1]) for r in rows)+'\n'
        old=v['code'].splitlines()[v['line']-1].strip()
        fixed=v['body'].splitlines()[v['line']-1].strip()
        entry=dict(id=i,group=v['group'],title=v['title'],variant=v['num'],code=v['code'],tests=tests)
        catalog.append(entry)
        answers.append(dict(id=i,group=group,name=name,line=v['line'],fault=old,correct=fixed,
           actual=[values[a][1] for a in chosen],failed=sum(values[a][0]!=values[a][1] for a in chosen),rows=rows))
    assert next(it,None)==None
    dest.mkdir(parents=True,exist_ok=True)
    for data,key in zip(catalog,answers):
        folder=dest/key['group']; folder.mkdir(exist_ok=True)
        for suffix,text in [('程序',data['code']),('测试',data['tests'])]:
            fn=folder/(key['name']+'_'+suffix+'.txt')
            if fn.exists() and fn.read_text(encoding='utf-8-sig')!=text:
                raise FileExistsError('已有同名文件内容不同，换一个输出目录：'+str(fn))
            fn.write_text(text,encoding='utf-8-sig')
    (ROOT/'Studio'/'Cases.json').write_text(json.dumps(catalog,ensure_ascii=False,separators=(',',':')),encoding='utf-8')
    (WORK/'truth.json').write_text(json.dumps(answers,ensure_ascii=False),encoding='utf-8')
    with (dest/'参考答案.csv').open('w',encoding='utf-8-sig',newline='') as f:
        w=csv.writer(f);w.writerow(['编号','类别','样例','故障行','故障代码','正确代码','测试数','失败数'])
        for key in answers:w.writerow([key['id'],key['group'],key['name'],key['line'],key['fault'],key['correct'],len(key['rows']),key['failed']])
    print(len(catalog),'programs,',sum(len(a['rows']) for a in answers),'tests,',sum(a['failed'] for a in answers),'failed')
if __name__=='__main__':generate(Path(sys.argv[1]) if len(sys.argv)>1 else ROOT/'Cases')
