'use strict';
const $=id=>document.getElementById(id);
const icons={
 grid:'M3 3h7v7H3z M14 3h7v7h-7z M3 14h7v7H3z M14 14h7v7h-7z',
 book:'M12 6Q8 3 2 5v14q6-2 10 1 4-3 10-1V5q-6-2-10 1v14',
 export:'M12 3v12m-5-5 5 5 5-5 M4 15v5h16v-5',
 reset:'M4 10a8 8 0 1 1 1 7M4 4v6h6',
 tune:'M3 7h4m4 0h10M3 17h10m4 0h4 M7 4v6h4V4z M13 14v6h4v-6z',
 play:'M6 4 20 12 6 20z',
 check:'M21 12a9 9 0 1 1-18 0 9 9 0 1 1 18 0 M8 12l3 3 5-6',
 file:'M5 3h9l5 5v13H5z M13 3v6h6M8 13h8M8 17h5',
 split:'M5 5v12 M5 13Q19 13 19 6M2 2h6v5H2zM16 2h6v5h-6zM2 17h6v5H2z',
 nodes:'M9 4h6v5H9z M2 16h6v5H2z M16 16h6v5h-6z M12 9v4M5 16v-3h14v3',
 chart:'M4 20h16M6 16v-5M12 16V4M18 16V8',
 layers:'M2 7l10-5 10 5-10 5zM2 12l10 5 10-5M2 17l10 5 10-5',
 log:'M3 4h18v16H3zM7 9l3 3-3 3M13 15h4',
 right:'M4 12h15m-6-6 6 6-6 6', left:'M20 12H5m6-6-6 6 6 6',
 clock:'M21 12a9 9 0 1 1-18 0 9 9 0 1 1 18 0 M12 7v5l4 2'
};
function icon(id,size=17){return `<i><svg width="${size}" height="${size}" viewBox="0 0 24 24" fill="${id==='play'?'currentColor':'none'}" stroke="currentColor" stroke-linecap="round" stroke-linejoin="round" stroke-width="1.8" aria-hidden="true"><path d="${icons[id]}"/></svg></i>`}
document.querySelectorAll('[data-i]').forEach(e=>e.outerHTML=icon(e.dataset.i));
const titles={
 2:['例 2','候选缩减与阻塞',['a','b','c'],'c'],
 4:['例 4','控制流汇合处的来源检查',['m'],'m'],
 7:['例 7','跨观测复用与自然分解',['a1','b1','c1','a2','b2','c2'],'c1'],
 8:['例 8','固定共享组件后的两个分支',['s','a1','b1','a2','b2'],'s'],
 9:['例 9','四个子句的分割判定',['x1','x2','x3','x4','x5'],'x3'],
 fig3:['图 3','跨分支剔除严格超集',['s','a1','b1','a2','b2'],'s'],
 shared:['工程自检','12 条通道共享一个组件',['s',...Array.from({length:12},(_,i)=>'a'+(i+1))],'s']
};
const esc=s=>String(s).replaceAll('&','&amp;').replaceAll('<','&lt;').replaceAll('>','&gt;').replaceAll('"','&quot;');
const pct=x=>(100*x).toFixed(3).replace(/0+$/,'').replace(/\.$/,'')+'%';
const value=x=>Number(x.toPrecision(6)).toString();
const variable=s=>esc(s).replace(/^b_x([1-5])$/,'x<sub>$1</sub>').replace(/^b_(.+)$/,'b<sub>$1</sub>');
const set=xs=>xs.length?'{'+xs.map(variable).join(', ')+'}':'∅';
const cnf=s=>esc(s).replaceAll(' OR ',' ∨ ').replaceAll(' AND ',' ∧ ').replaceAll('!','¬').replaceAll('b_x','x');
const badge=(s,style='')=>`<span class="badge ${style}">${s}</span>`;
const chips=ds=>`<div class="chips">${ds.length?ds.map(d=>`<span class="chip">${esc(d)}</span>`).join(''):badge('无可行诊断','demo')}</div>`;
const kv=(k,v)=>`<div class="kv"><span>${k}</span><b>${v}</b></div>`;
const head=(i,s)=>`<h3>${icon(i,19)}${s}</h3>`;
const rule=(n,title,s)=>`<div class="rule"><span>${n}</span><div><h4>${title}</h4><p>${s}</p></div></div>`;
let data,lesson,busy=false,demo=true,tab='decision',candidate=3,step=0,timer,dirty=false;
const id=()=>$('case').value, mode=()=>$('mode').value;
function send(s){window.chrome.webview.postMessage(s)}
function toast(s){clearTimeout(timer);$('toast').textContent=s;$('toast').hidden=false;timer=setTimeout(()=>$('toast').hidden=true,3800)}
function mark(v=true){
 dirty=v;$('hint').classList.toggle('dirty',dirty);
 $('hint').textContent=dirty?'参数已修改，运行后更新右侧结果':'参数更改后，点击运行或按 Ctrl + Enter';
 $('save').disabled=dirty||busy||!data;
}
function controls(){
 const is9=id()==='9',stage=mode()==='stage', fixed=mode()==='fixed';
 $('mode').querySelector('[value="compress"]').disabled=is9;
 $('timing').hidden=!stage;$('manual').hidden=!fixed;
 $('split').hidden=!['stage','cost','fixed'].includes(mode());
 $('ratios').hidden=fixed;
 $('max').min=fixed?'1':'0';
 if(fixed&&$('max').value==='0')$('max').value=1;
 $('compInputs').hidden=is9;$('skip').hidden=!is9;
 $('switch').querySelectorAll('button').forEach(b=>b.classList.toggle('active',Number(b.dataset.t)===+demo));
 $('timeTip').textContent=demo?'固定测试输入，仅用于演示判定流程。':'使用本机短链计时估计，结果可能随环境变化。';
 for(const el of $('fields').querySelectorAll('input, select,button'))el.disabled=busy||!!el.closest('[hidden]');
 $('reset').disabled=$('walk').disabled=busy;
 $('run').querySelector('span').textContent=busy?'正在求解…':'运行代码';
 $('save').disabled=busy||dirty||!data;
}
function preset(){
 const key=id(), t=titles[key];
 $('mode').value=key==='9'||key==='shared'?'stage':key==='fig3'||key==='8'?'fixed':'natural';
 demo=key==='9';$('max').value=key==='shared'?5:1;$('eps').value=.25;$('tau').value=.1;
 $('reuse').checked=true;$('budget').value=10000;
 $('var').innerHTML=t[2].map(n=>`<option value="${n}">${key==='9'?n:'b_'+n}</option>`).join('');
 $('var').value=t[3];controls();
}
function run(){
 if(busy||!$('fields').reportValidity())return;
 const msg=['run',id(),mode(),$('max').disabled?1:$('max').value,$('eps').disabled ? .25 : $('eps').value,
   $('tau').disabled ? .1 : $('tau').value,+demo,+$('reuse').checked,$('budget').disabled?10000:$('budget').value,$('var').value].join(' ');
 busy=true;controls();send(msg);
}
$('fields').onsubmit=e=>{e.preventDefault();run()};
$('case').onchange=()=>{preset();run()};
$('reset').onclick=()=>{preset();run()};
$('fields').oninput=e=>{if(e.target.id!=='case'){controls();mark()}};
$('switch').onclick=e=>{const b=e.target.closest('[data-t]');if(!b)return;demo=b.dataset.t==='1';controls();mark()};
$('save').onclick=()=>send('save');
$('walk').onclick=()=>{
 if(busy)return;
 if(lesson)return showLesson(step);
 busy=true;controls();send('lesson');
};
function back(){
 $('lesson').hidden=true;$('desk').hidden=false;$('save').hidden=false;
 $('workspace').classList.add('active');$('walk').classList.remove('active');controls();
 if(!data&&!busy)run();
}
$('workspace').onclick=back;
window.addEventListener('keydown',e=>{
 if(!$('sourcePane').hidden)return;
 if(!$('lesson').hidden){
   if(e.key==='ArrowRight'||e.key==='ArrowLeft')showLesson(step+(e.key==='ArrowRight'?1:-1));
   if(e.key==='Escape')back();
 }else if(e.ctrlKey&&e.key==='Enter')run();
});
function summary(a){
 const t=titles[a.id],only=a.mode==='compress', w=[...new Set((a.decisions||[]).flatMap(d=>d.w))];
 const fields=only?
 [['file','原始子句',a.rawCount],['layers','压缩子句',a.count],['nodes','观测数',a.obs.length],['check','区域复用',a.obs.flatMap(o=>o.steps).filter(r=>r.action==='复用').length]]:
 [['file',a.id==='9'?'输入子句':'子句压缩',a.id==='9'?a.count+'<small>条 · 8 个文字</small>':a.rawCount+' → '+a.count],
 ['split','实际连接集 W',set(w)],['nodes','求解分支',a.branches.length+'<small>个</small>'],['check','极小诊断',a.result.length+'<small>个</small>']];
 return `<div class="title"><span class="kicker">${t[0]}</span><h1>${t[1]}</h1><div class="spacer"></div>
 ${a.table?badge('教学预设 · 非实测','demo'):''}${badge(icon('check',15)+(only?'压缩完成':'原式核验通过'))}</div>
 <div class="stats">${fields.map(([i,name,n],j)=>`<div><span>${icon(i,16)}${name}</span><b class="${j===1||j===3?'value':''}">${n}</b></div>`).join('')}</div>`;
}
function draw(){
 $('view').innerHTML=summary(data)+`<div class="tabs">${[
 ['round','layers','多观测压缩','算法 1'],['decision','split','分割判定',data.mode==='stage'?'算法 3':''],['branch','nodes','诊断枚举','算法 2'],['log','log','运行记录','']
 ].filter(t=>data.mode!=='compress'||['round','log'].includes(t[0])).map(([k,i,n,h])=>`<button data-tab="${k}" class="${k===tab?'active':''}">${icon(i)}${n}<small>${h}</small></button>`).join('')}</div><div class="stack" id="body"></div>`;
 $('body').innerHTML=tab==='round'?compression(data):tab==='decision'?decision(data):tab==='branch'?branches(data):logs(data);
}
$('view').onclick=e=>{
 const b=e.target.closest('button');if(!b)return;
 if(b.dataset.tab){tab=b.dataset.tab;draw()}
 if(b.dataset.x){candidate=Number(b.dataset.x);draw()}
 if(b.dataset.guide)$('walk').click();
};
function updates(a){
 if(a.sourceJob)return;
 if(a.captured)return;
 if(a.saved){toast('文件已保存');return}
 busy=false;controls();
 if(a.error){toast(a.error);if(!data)$('view').innerHTML='<div class="card">'+esc(a.error)+'</div>';return}
 if(a.lesson){lesson=a;showLesson(0);return}
 data=a;mark(false);
 tab=a.mode==='compress'?'round':a.mode==='natural'&&['4','7'].includes(a.id)?'round':
     ['natural','fixed'].includes(a.mode)?'branch':'decision';
 const chosen=a.decisions?.[0]?.candidate[0]||a.decisions?.[0]?.w[0]||'';
 candidate=/^b_x[234]$/.test(chosen)?Number(chosen.slice(-1)):3;
 draw();$('main').scrollTop=0;
}
window.chrome.webview.addEventListener('message',e=>updates(e.data));
function picture(x,eps,interactive=true){
 const terms=['x₁','x₂','x₃','x₄','x₅'], limit=4*(1+eps);
 const v=i=>i===x?`<strong>${terms[i-1]}</strong>`:terms[i-1];
 function group(first,last,cls,k){
   const load=2*(last-first+1);let s='';
   for(let i=first;i<=last;i++){
     if(i>first)s+=`<div class="join"><span>${terms[i-1]}</span></div>`;
     s+=`<div class="clause"><small>C${i}</small><div>${i>1?'¬':''}${v(i)} ∨ ${v(i+1)}</div></div>`;
   }
   return `<div class="group ${cls} ${load>limit?'over':''}"><div><span>块 B${k}</span><span>${load} 个文字</span></div><div class="parts">${s}</div></div>`;
 }
 const split=x-1,loads=[split*2,8-2*split],ok=Math.max(...loads)<=limit;
 return `<div class="hero"><div class="graph" style="grid-template-columns:${split}fr 12% ${4-split}fr">
  ${group(1,split,'',1)}<div class="bridge"><small>候选连接变量</small><b>${terms[x-1]}</b></div>${group(x,4,'right',2)}</div></div>
  <div class="loads">${loads.map((l,i)=>`<div class="load">B${i+1} 负载 <div class="track" style="--limit:${limit/8*100}%"><i class="${l>limit?'red':i?'green':''}" style="width:${l/8*100}%"></i></div><b>${l} / ${value(limit)}</b></div>`).join('')}</div>
  <div class="between segment-head"><p class="info">单块上限 (1 + ${eps}) × 8 ÷ 2 = <strong>${value(limit)}</strong>。${ok?'两块均含内部变量。':'较大块超出上限。'}${interactive?'切换候选只更新示意图。':''}</p>${badge(ok?'负载合格':'负载超限',ok?'':'demo')}</div>`;
}
function baseline(b,a){
 let choice=b.candidate.map(variable).join('、');
 return `<div class="card"><div class="between">${head('chart','式（11）相对收益')}${badge('成本对照','blue')}</div>
 ${b.split?`<div class="between top"><strong class="big positive">${pct(b.gain)}</strong><span class="note">候选 ${choice} · 无量纲</span></div>
 ${kv('直接成本 C(n)','1 + 2⁵ = 33') }${kv('分割成本 C(Π)',b.split===29?'1 + 2 × (4 + 5 + 5) = 29':value(b.split))}
 <p class="info bottom">G = 1 − ${b.split} / 33 ${b.gain>a.tau?'&gt;':'≤'} τ。基准策略${b.gain>a.tau?'接受分割':'回退'}。</p>`:
 '<p class="info top">预算内没有可比较的划分。基准策略直接求解。</p>'}</div>`;
}
function timing(a,d,index){
 const stage=a.mode==='stage',ok=d.w.length;
 const caption=stage?'两阶段分割判定':a.mode==='natural'?'自然分解':a.mode==='fixed'?'指定连接变量':'相对成本判定';
 let s=`<div class="between">${head('clock',caption+(a.groups>1?' · 分量 '+(index+1):''))}${badge((stage?'第 '+String(d.line).padStart(2,'0')+' 行 · ':'')+(ok?'分割':'直接求解'),ok?'':'blue')}</div>`;
 if(!stage){
  s+=`<p class="info top">${esc(d.reason)}。W = ${set(d.w)}，本次未调用算法 3。</p>`;
  if(a.mode==='cost'&&d.split)s+=kv('直接成本',value(d.direct))+kv('分割成本',value(d.split))+kv('预测收益',pct(d.gain));
 }else{
  s+=rule(1,d.line===1?'跳过搜索':'启动搜索',`Tdir = ${value(d.dir)} ms ${d.line===1?'≤':'&gt;'} max(4, ${value(d.start)}) ms`);
  if(d.line===1)s+=rule(2,'未执行第二阶段','算法 2 用一次空赋值完整求解此分量。');
  else if(d.rho!==undefined){
    const pass=1-d.rho>a.tau;
    s+=rule(2,esc(d.reason),`ρ = ${value(d.rho)}，1 − ρ = <b>${pct(1-d.rho)}</b> ${pass?'&gt;':'≤'} τ = ${pct(a.tau)}`);
    s+=`<details><summary>查看各项用时估计与负载</summary>${kv('分支化简 Tsimp',value(d.simp)+' ms') }${kv('局部枚举 Tenum',value(d.enumerate)+' ms') }${kv('诊断合并 Tmerge',value(d.merge)+' ms')}<p class="info top">ρ = (Tsimp + Tenum + Tmerge) / Tdir。搜索启动开销不再重复计入。</p></details>`;
  }else s+=rule(2,d.reason,'不再进行剩余用时比较。');
  if(d.line!==1)s+=`<p class="info bottom">U = ${set(d.u)}　核验 ${d.verified} 个候选　W = ${set(d.w)}${d.loads.length?'　负载 '+d.loads.join(' / '):''}</p>`;
 }
 return `<div class="card">${s}</div>`;
}
function decision(a){
 const panels=a.decisions.map((d,i)=>timing(a,d,i)).join('');
 if(a.id==='9')return `<div class="card"><div class="between segment-head">${head('split','连接变量与负载')}
   <div class="row"><span class="note">查看候选</span><div class="seg">${[2,3,4].map(i=>`<button data-x="${i}" class="${candidate===i?'active':''}"><span>x<sub>${i}</sub></span></button>`).join('')}</div></div></div>
   ${picture(candidate,a.eps)}</div><div class="duo">${baseline(a.baseline,a)}${panels}</div>
   <div class="between"><button class="link" data-guide="1">${icon('book')}逐行对照论文与 C++ 源码</button><button class="link" data-tab="branch">查看分支与极小诊断 ${icon('right')}</button></div>`;
 return `<div class="card"><div class="between">${head('nodes','自然分解')}${badge(a.groups+' 个连通分量','blue')}</div><div class="formula">${cnf(a.cnf)}</div>
 <p class="info top">算法 2 第 03 行按所有变量的连通关系分组。第 04 行为每个分量单独选择 W。</p></div>${panels}<button class="link" data-tab="branch">查看各分量的求解分支 ${icon('right')}</button>`;
}


function compression(a){
 if(a.id==='9')return `<div class="card">${head('file','直接输入四条子句')}<div class="formula">${cnf(a.cnf)}</div>
 <p class="info top">例 9 给出抽象 CNF，直接进入算法 2。为演示算法 3，把 x₁ 到 x₅ 当作故障指示量。可切换到例 7 查看算法 1。</p></div>`;
 const steps=a.obs.flatMap(o=>o.steps);
 return `<div class="card"><div class="between">${head('layers','多观测压缩')}${badge('复用 '+steps.filter(s=>s.action==='复用').length+' 次 · 新建 '+steps.filter(s=>s.action==='新建').length+' 次')}</div>
 <p class="info top">每条观测先检查历史来源，再复用编码或重新消元。点击下方观测可展开区域约束。</p>
 <table><thead><tr><th>观测</th><th>输入与断言</th><th>新增子句</th><th>累计</th><th>复用区域</th></tr></thead><tbody>
 ${a.obs.map((o,i)=>`<tr><td>o${i+1}</td><td><code>${esc(o.values)}</code></td><td>+${o.added}</td><td>${o.total}</td><td>${o.steps.filter(s=>s.action==='复用').length} / ${o.steps.length}</td></tr>`).join('')}</tbody></table>
 ${a.obs.map((o,i)=>`<details ${i===(a.obs.length>=3?2:0)?'open':''}><summary>o${i+1}　各区域的来源与编码</summary>
 ${o.steps.map(s=>`<p class="info top"><b>${esc(s.region)}</b>　${badge(s.action+(s.sources.length?' o'+s.sources.join(', o'):''),s.action==='复用'?'':'blue')}
 ${s.pred.length?'　前驱来源 '+s.pred.map(xs=>'{'+xs.join(',')+'}').join(' '):''}
 ${s.rejected?`<span class="warning">　式（4）触发，拒绝 ${s.rejected} 项不等价关系</span>`:''}　<code>${cnf(s.clause)}</code></p>`).join('')}</details>`).join('')}
 </div><div class="card">${head('file','压缩公式 Φcmp')}<div class="formula">${cnf(a.cnf)}</div><details><summary>展开原始公式</summary><div class="formula">${cnf(a.raw)}</div></details></div>`;
}
function branches(a){
 const result=`<div class="card"><div class="between segment-head">${head('check','全部子集极小诊断')}${badge(a.result.length+' 个诊断')}</div><div class="top">${chips(a.result)}</div>
 <p class="info top">${a.result[0]==='∅'?'空诊断是唯一的极小诊断，所有组件都可保持健康。':'已在原公式上检查可行性和真子集。按式（8）阻塞所有输出后，无遗漏的极小诊断。'}</p>
 <details><summary>查看故障变量与源语句</summary>${a.metadata.map(([k,v])=>`<p class="info top"><b>${esc(k)}</b>　${esc(v)}</p>`).join('')}</details></div>`;
 const parts=a.branches.map((b,i)=>{
  const discarded=b.candidates.filter(d=>a.groups===1&&!a.result.includes(d));
  return `<div class="card"><div class="between segment-head">${head('nodes','分支 '+(i+1)+'　'+cnf(b.label))}${badge('分量 '+b.component+' · '+b.blocks+' 个剩余块','blue')}</div>
    <div class="formula">${cnf(b.reduced)}</div>
    <p class="info top">第 09–13 行　固定故障与各块的局部诊断做集合并</p>
    <div class="chips top">${b.candidates.length?b.candidates.map(d=>`<span class="chip ${discarded.includes(d)?'dim':''}">${esc(d)}</span>`).join(''):badge('当前分支无解','demo')}</div>
    ${discarded.length?`<p class="info top warning">第 14 行　跨分支筛选后删除 ${discarded.map(esc).join('、')}，存在更小的可行解释。</p>`:''}
    ${b.reduced==='TRUE'?'<p class="info top">化简后为真。即使没有剩余块，也要保留已固定的故障。</p>':''}</div>`;
 }).join('');
 return result+`<div class="duo">${parts}</div><p class="info">第 14 行在同一分量内合并各分支并删除严格超集。第 16 行对独立分量做笛卡尔积，合并所选诊断。</p>`;
}
function logs(a){
 return `<div class="card"><div class="between">${head('log','本次运行的 C++ 轨迹')}${badge('实时计算','blue')}</div>
 <div class="log top">${esc(a.log1+(a.trace?'\n'+a.trace:''))}</div></div>`;
}
const sourceNames=['Example9.cpp','Algorithm2.cpp','Algorithm3.cpp','Search3.cpp','Partition.cpp','Timing3.cpp','Verify3.cpp'];
const pseudo=[
 'Tdir ≤ max(4 ms, Tstart) 时返回 ∅',
 '按非故障变量合并子句，得到 𝒜',
 'U ← 各组故障变量集的交集',
 '|U| > smax 时返回 ∅',
 'ρ ← EstimateIfApplicable(𝒜, U)',
 'ρ 已知且 1 − ρ ≤ τ 时返回 ∅',
 'Π ← Search(F₀, 𝒜, U, smax)',
 '没有可行划分时返回 ∅',
 '若 ρ 未知或 W(Π) ≠ U',
 'ρ ← RemainingRatio(F₀, Π)',
 '若 1 − ρ > τ 则返回 W(Π)',
 '返回 ∅，直接求解'
];


// 教程中的每步对应本次编译的源码区间和论文行号。
function steps(){
 const real=lesson.real.decisions[0],demo=lesson.demo.decisions[0];
 return [
 ['识别输入','四个子句连成一条链',[],0,9,21,[13,16,17],
 '例 9 直接给出 CNF。为演示算法 3，把五个变量都登记为故障指示量。正负号决定子句真假，统计连通性时取绝对值。四个子句组成一个自然分量，算法 2 第 04 行把它交给算法 3。',
 'C₁ = x₁ ∨ x₂　 C₂ = ¬x₂ ∨ x₃　 C₃ = ¬x₃ ∨ x₄　 C₄ = ¬x₄ ∨ x₅\nn = 5　 L = 4 × 2 = 8　 smax = 1　 ε = 0.25　 τ = 0.1'],
 ['启动门槛','第 01 行先判断搜索是否值得',[1],2,81,88,[82,83,87,88],
 `本机短链模型估计 Tdir = <b>${value(real.dir)} ms</b>，Tstart = ${value(real.start)} ms。${real.line===1?'没有同时超过 4 ms 和启动开销，因此这条路径在第 01 行结束，算法 2 仍完整求解。':'本次估计已超过启动门槛，继续往下核验。'}为逐行展示剩余逻辑，下面使用 Verify3.cpp 中的固定教学输入，保留全部判定条件。`,
 '教学输入　Tdir = 16 ms　 Tstart = (5 + 8) × 0.125 = 1.625 ms\n16 > max(4, 1.625)　进入搜索准备阶段'],
 ['必选集合 U','哪些变量一定要选？',[2,3,4],2,90,97,[91,94,97],
 '全部变量都被登记为故障变量。暂时忽略故障超边后，每条子句独立成组。四组没有共同变量，因此 <b>U = ∅</b>。这只表示没有必须选取的变量，仍可能存在有效的连接变量。',
 '𝒜 = { {x₁,x₂}, {x₂,x₃}, {x₃,x₄}, {x₄,x₅} }\n|U| = 0 ≤ smax = 1　通过预算检查'],
 ['提前估计','为什么第 06 行没有提前返回？',[5,6],2,42,55,[47,48,51,53],
 '仅当 U 非空、必选变量只以正文字出现、规模在参考范围内、每组仍有故障变量且移除 U 后能形成多个块时，才提前估计。例 9 在第一个条件就停止了试算。<b>ρ 未知</b>并不表示收益为零。',
 'EstimateIfApplicable → std::nullopt\n第 06 行的 out.rho 为空，继续执行第 07 行'],
 ['候选连接变量','从 5 个变量缩小到 3 个候选',[7],3,155,168,[159,160,161,163],
 '连接变量必须跨组。x₁ 和 x₅ 各只出现在一组，移除它们无法断开链。x₂、x₃、x₄ 各在两组出现。U 为空，smax 为 1，搜索只尝试三个单变量集合。',
 '出现组数　x₁ → 1　 x₂ → 2　 x₃ → 2　 x₄ → 2　 x₅ → 1\n候选 W　{x₂}　{x₃}　{x₄}'],
 ['负载与式（9）','为什么只有 x₃ 通过负载检查？',[7,8],3,190,204,[195,196,197],
 '按原子句的文字出现次数计负载，连接文字也计入。移除任一候选的超边只产生两个实际块，不能拆成更多独立目标块。每块还须含有内部变量，跨块的变量集合须恰好等于 W。',
 '单块上限 = (1 + 0.25) × 8 / 2 = 5\nx₂　2 | 6　超限　　 x₃　4 | 4　通过　　 x₄　6 | 2　超限'],
 ['基准预测收益','用式（10）和（11）核对 12.12%',[],4,100,111,[103,104,105],
 '这是论文独立的基准策略，见 Example9.cpp 第 27 行。每块有两个内部变量，C(2) = 1 + 2² = 5。固定一个连接变量产生两个分支，每个分支的化简成本为 0.5 × 8 = 4。<b>33 与 29 是相对成本，没有毫秒单位。</b>',
 'C(5) = 1 + 2⁵ = 33　　 C(Π) = 1 + 2 × (4 + 5 + 5) = 29\nG = 1 − 29 / 33 = 4 / 33 ≈ 12.12% > 10%'],
 ['重估剩余用时','第 09–10 行计算 ρ',[9,10],2,22,38,[24,25,29,32,36],
 'ρ 此前未知，且 W ≠ U。每块移去 x₃ 后有两个故障变量、三个剩余文字。教学表对两个故障变量给出的参考时间为 2 ms、参考长度为 2，所以每块估计 2 × 3 / 2 = 3 ms。启动成本已经发生，不重复计入。',
 `Tsimp = 2 × 8 × 0.0625 = ${demo.simp} ms　 Tenum = 2 × (3 + 3) = ${demo.enumerate} ms\nTmerge = 2 × 2 × 0.125 = ${demo.merge} ms　 ρ = 13.5 / 16 = ${demo.rho}`],
 ['接受或回退','第 11–12 行严格比较阈值',[11,12],2,121,128,[122,124,125,126,128],
 '教学路径的收益为 <b>15.625%</b>，超过 10%，算法 3 返回 {x₃}。第 12 行只在判定未通过时执行。可回工作台把 τ 设成 0.15625 再运行，收益恰好等于阈值时会回退。',
 `1 − ρ = 1 − ${demo.rho} = ${demo.gain} > 0.1　→　W = {x₃}\n若 τ = 0.15625，则收益没有严格超过阈值　→　W = ∅`],
 ['分支与极小诊断','回到算法 2，合并两个分支',[],1,99,112,[99,101,108],
 '当 x₃ = 1，第三条子句要求 x₄ = 1，第四条又要求 x₅ = 1。当 x₃ = 0，第二条要求 x₂ = 0，第一条要求 x₁ = 1。{x₁} 是 {x₁,x₃,x₄,x₅} 的真子集，所以后者应删除。走直接求解路径也得到同一解集。',
 'x₃ = 1　{ x₁,x₃,x₄,x₅ }　或　{ x₂,x₃,x₄,x₅ }\nx₃ = 0　{ x₁ }　　 最终　{ x₁ }　和　{ x₂,x₃,x₄,x₅ }']
 ];
}
function showLesson(n){
 const list=steps();step=Math.max(0,Math.min(n,list.length-1));
 $('lesson').hidden=false;$('desk').hidden=true;$('save').hidden=true;
 $('walk').classList.add('active');$('workspace').classList.remove('active');
 const [name,title,ps,f,first,last,marks,txt,formula]=list[step];
 $('steps').innerHTML=`<button class="back link" data-back="true">${icon('left')}返回诊断工作台</button><h4>例 9　/　算法 3</h4>`+
 list.map((s,i)=>`<button data-step="${i}" class="step ${i===step?'current':''}"><span class="num">${i+1}</span>${s[0]}</button>`).join('')+
 '<p>用 ← → 切换步骤，按 Esc 返回工作台。讲解固定使用论文参数和教学输入，不覆盖你的运行设置。</p>';
 const lines=files[f].split(/\r?\n/);
 let excerpt='';
 for(let i=first;i<=last;i++){
  const line=lines[i-1]||'';
  excerpt+=`<div class="${marks.includes(i)?'current':''}"><b>${i}</b><span class="${line.trim().startsWith('//')?'comment':''}">${esc(line)}</span></div>`;
 }
 $('page').innerHTML=`<div class="title"><span class="kicker">${step+1} / ${list.length}</span><h1>${title}</h1><div class="spacer"></div>
 <button class="outline" data-step="${step-1}" ${step?'':'disabled'}>${icon('left')}上一步</button>
 <button class="primary" ${step===list.length-1?'data-back="true"':'data-step="'+(step+1)+'"'}>${step===list.length-1?'回工作台':'下一步'}${icon('right')}</button></div>
 <div class="stack"><div class="card">
 <p class="guideText">${txt}</p><div class="guideMath">${formula}</div>
 ${step===5?picture(3,.25,false):''}</div>
 <div class="pairing"><div class="card"><div class="between">${head('book','论文伪代码') }${badge('算法 3','blue')}</div>
 <div class="pseudo top">${pseudo.map((s,i)=>`<button class="${ps.includes(i+1)?'current':''}" data-step="${[1,2,2,2,3,3,4,5,7,7,8,8][i]}"><b>${String(i+1).padStart(2,'0')}</b>${s}</button>`).join('')}</div></div>
 <div class="card"><div class="between"><span class="file">${sourceNames[f]}</span><small>第 ${first}–${last} 行</small></div><div class="code top">${excerpt}</div>
 <p class="info top">${step===6?'这里对照式（10）和式（11）。相对成本没有参与算法 3 的时间判定。':step===9?'这里已返回算法 2，InsertMinimal 按包含关系删除严格超集。':step===0?'负号表示否定。代码中整数 3 对应 x₃，−3 对应 ¬x₃。':'高亮显示本步对应的 C++ 语句。点击左侧伪代码可跳转到相应步骤。'}</p>
 </div></div></div>`;
 $('guideScroll').scrollTop=0;
}
$('lesson').onclick=e=>{
 const b=e.target.closest('button');if(!b)return;
 if(b.dataset.step!==undefined)showLesson(Number(b.dataset.step));else if(b.dataset.back)back();
};
window.addEventListener('error',e=>{
 const message='界面运行异常（第 '+e.lineno+' 行）'+e.message;
 if(selfTest)send('test '+message);
 else toast(message);
});
preset();if(selfTest)run();
