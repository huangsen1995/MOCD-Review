"""Independently recompute all 1320 plotted times from the unrounded raw records."""
from pathlib import Path
import sys,os,statistics as st,math,collections,json,csv,zipfile,xml.etree.ElementTree as ET,hashlib
B=Path(__file__).resolve().parent
D=Path(os.getenv('BM_OUT',B.parent/'.work/latest'))
ppt='--svg-only' not in sys.argv
def load(filename):
    with (D/filename).open(encoding='utf-8-sig') as fp:return list(csv.DictReader(fp))
methods=['MOCD','CFaults','HSD','BugAssist','SNIPER','DC']
lo,hi=json.loads((D/'panels.json').read_text('utf8'))[0].get('limits',[.02,10])
assert 0<lo<hi
raw=load('runs.csv')
rows=load('逐例耗时_ms.csv')
assert len(rows)==220 and len(raw)==7920
seen={}
for r in raw:
    k=(int(r['case']),r['method'],int(r['round']))
    assert k not in seen and r['matches_reference_output']=='1'
    assert int(r['total_ns'])==int(r['model_ns'])+int(r['diagnose_ns'])
    seen[k]=r
med={}
for i in range(1,221):
    for m in methods:
        t=[int(seen[i,m,j]['total_ns']) for j in range(1,6)]
        med[i,m]=st.median(t)/1e6
        assert lo<med[i,m]<hi and abs(float(rows[i-1][m+' (ms)'])-med[i,m])<1e-10
        assert rows[i-1]['程序']==seen[i,m,1]['title'] and int(rows[i-1]['编号'])==i
    for j in range(6):
        assert sorted(int(seen[i,m,j]['sequence']) for m in methods)==list(range(1,7))
        assert seen[i,'MOCD',j]['shared']=='1'
        assert seen[i,'MOCD',j]['diagnoses']==seen[i,'HSD',j]['diagnoses']==seen[i,'DC',j]['diagnoses']
print(len(med),'medians, 6600 measured calls, 1320 warmups OK')
def scale(t):return (math.log10(t)-math.log10(lo))/(math.log10(hi)-math.log10(lo))
errors=[]
stem='MOCD_运行时间散点图'
svg=ET.parse(D/(stem+'.svg'))
if ppt:
    with zipfile.ZipFile(D/(stem+'_可编辑版.pptx')) as arc:
        assert not arc.testzip()
        root=ET.fromstring(arc.read('ppt/slides/slide1.xml'))
        assert not root.findall('.//{*}pic')
        assert len(root.findall('.//{*}spTree/{*}grpSp'))==5
        ns=ET.fromstring(arc.read('ppt/notesSlides/notesSlide1.xml'))
        note=' '.join(t.text or '' for t in ns.findall('.//{*}t'))
        assert 'MOCD_Shared' in note and 'MOCD_Fast_A1' not in note and '逐例耗时_ms.csv' in note
        assert len(ns.findall('.//{*}buChar'))>=4
        print('Notes',note[-156:])
        for p in root.findall('.//{*}grpSp/{*}grpSpPr/{*}xfrm'):
            assert p.find('{*}off').attrib==p.find('{*}chOff').attrib
            assert p.find('{*}ext').attrib==p.find('{*}chExt').attrib
        shapes={n[0][0].get('name'):n for n in root.findall('.//{*}sp')}
        assert sum(x.find("./{*}spPr/{*}prstGeom[@prst='ellipse']") is not None for x in shapes.values())==1100
def center(sp):
    xf=sp.find('./{*}spPr/{*}xfrm')
    off=xf.find('{*}off');ext=xf.find('{*}ext')
    return [(int(off.get(axis))+int(ext.get('c'+axis))/2)/19050 for axis in ('x','y')]
for j,m in enumerate(methods[1:]):
    x=94+(j if j<3 else j-2.5)*358
    y=54+336*(j//3)
    key='('+chr(j+97)+') '
    dots=svg.find(".//*[@id='"+m+"-220']").findall('.//{*}use')
    assert len(dots)==220
    if ppt:
        for t in (.02,.1,.5,2,10):
            for n,kind in enumerate(['横轴刻度','纵轴刻度']):
                sp=shapes[key+kind+' '+str(t)]
                assert float(sp.find('.//{*}t').text)==t
                errors.append(abs(center(sp)[n]-[x+289*scale(t),y+255*(1-scale(t))][n]))
    for i,point in enumerate(dots,1):
        u=x+289*scale(med[i,'MOCD'])
        v=y+255*(1-scale(med[i,m]))
        errors.extend([abs(float(point.get('x'))/.75-u),abs(float(point.get('y'))/.75-v)])
        if ppt:
            xx,yy=center(shapes[key+f'样例 {i:03}'])
            errors.extend([abs(xx-u),abs(yy-v)])
    print('verified',m,len(dots),'pairs')
assert max(errors)<.0001,max(errors)
print('Max coordinate deviation in design pixels:',max(errors))
print("Plot verification passed")
