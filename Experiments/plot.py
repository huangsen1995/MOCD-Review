from pathlib import Path
import csv,json,string
import matplotlib as mpl
mpl.use('Agg')
from matplotlib import pyplot as plt
from matplotlib.ticker import NullLocator,FixedLocator,FixedFormatter
from matplotlib.font_manager import FontProperties
from matplotlib.textpath import TextPath
from matplotlib.backends.backend_agg import FigureCanvasAgg
B=Path(__file__).resolve().parent; D=B.parent/'.work/latest'
import os
D=Path(os.getenv('BM_OUT',D))
from matplotlib import font_manager
fonts=['Times New Roman','SimSun']
chinese=True
if os.name!='nt':
    chinese=any(f.name=='Noto Sans CJK JP' for f in font_manager.fontManager.ttflist)
    fonts=['DejaVu Serif']+(['Noto Sans CJK JP'] if chinese else [])
mpl.rcParams.update({'font.family':fonts,'pdf.fonttype':42,'ps.fonttype':42,'svg.fonttype':'path','axes.unicode_minus':False,'axes.axisbelow':True,'svg.hashsalt':'MOCD','path.simplify':False})
W,H=1140,724
panels=json.loads((D/'panels.json').read_text(encoding='utf8'))
rows=list(csv.DictReader((D/'逐例耗时_ms.csv').open(encoding='utf-8-sig')))
assert len(rows)==220
fig=plt.figure(figsize=(W/96,H/96),dpi=96,facecolor='white')
lo,hi=panels[0].get('limits',[.02,10])
ticks=[.02,.1,.5,2,10] if (lo,hi)==(.02,10) else [lo,.1,1,hi]
if hi>10: ticks.insert(-1,10)
if lo<.02: ticks.insert(1,.01)
for i,p in enumerate(panels):
    x,y,w,h=(p[k] for k in ('x','y','w','h')); name=p['name']
    ax=fig.add_axes([x/W,1-(y+h)/H,w/W,h/H])
    ax.set_xscale('log'); ax.set_yscale('log')
    ax.set_xlim(lo,hi);ax.set_ylim(lo,hi)
    for axis in (ax.xaxis,ax.yaxis):
        axis.set_major_locator(FixedLocator(ticks))
        axis.set_major_formatter(FixedFormatter([str(t) for t in ticks]))
        axis.set_minor_locator(NullLocator())
    ax.tick_params(length=0,pad=8.0,labelsize=12.7)
    for key,sp in ax.spines.items():
        sp.set_linewidth(1.0 if key in ['left','bottom'] else .84)
        sp.set_edgecolor('#7893A9' if key in ['left','bottom'] else '#BECAD2')
    ax.grid(True,color='#BECAD2',linewidth=.82)
    ax.plot([lo,hi],[lo,hi],lw=1.46,color='#89A8C6',dashes=(3.3,3.0),zorder=1)
    px=[float(t['MOCD (ms)']) for t in rows];py=[float(t[name+' (ms)']) for t in rows]
    dots=ax.scatter(px,py,s=(5.7*.75)**2,edgecolors='none',color='#'+p['color'],alpha=.55,zorder=2)
    dots.set_gid(name+'-220');assert len(dots.get_offsets())==220
    for (u,v),(a,b) in zip(ax.transData.transform(dots.get_offsets()),p['pts']):
        assert abs(u-a)<.0001 and abs(H-v-b)<.0001
    fig.text((x+w/2)/W,1-(y-29)/H,'('+string.ascii_lowercase[i]+')  '+name,va='center',ha='center',fontsize=17.5,fontweight='bold')
fig.text(596.5/W,1-696/H,'MOCD 运行时间 / ms' if chinese else 'MOCD runtime / ms',ha='center',va='center',fontsize=18.3)
fig.text(20/W,1-348/H,'对比方法运行时间 / ms' if chinese else 'Comparison runtime / ms',ha='center',va='center',rotation=90,fontsize=17.0)
for suffix in ['png','pdf','svg']:
    fig.savefig(D/('MOCD_运行时间散点图.'+suffix),dpi=384,facecolor='white')
fig.savefig(D/'预览.png',dpi=106,facecolor='white')
plt.close(fig)
