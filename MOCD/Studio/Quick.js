'use strict';
const $=id=>document.getElementById(id);
const escapeText=s=>String(s).replaceAll('&','&amp;').replaceAll('<','&lt;').replaceAll('>','&gt;').replaceAll('"','&quot;');
const symbols={
 library:'M4 4h4v16H4zM11 4v16M15 5l4-1 3 15-4 1z',down:'M6 9l6 6 6-6',
 help:'M21 12a9 9 0 1 1-18 0 9 9 0 1 1 18 0 M9 9a3 3 0 1 1 4 2.8Q12 12.5 12 14 M12 17h.01',
 code:'M7 7l-5 5 5 5M17 7l5 5-5 5M14 4l-4 16',upload:'M12 16V3 M7 8l5-5 5 5 M4 15v5h16v-5',
 table:'M3 4h18v16H3z M3 9h18M3 14.5h18 M10 9v11',
 target:'M20 12a8 8 0 1 1-8-8 M16 12a4 4 0 1 1-4-4 M12 12l8-8 M17 4v3h3',
 play:'M7 4l12 8-12 8z',clock:'M21 12a9 9 0 1 1-18 0 9 9 0 0 1 18 0 M12 7v5l3 2',
 right:'M9 6l6 6-6 6',ok:'M5 12l5 5L20 7',fail:'M6 6l12 12 M6 18L18 6'
};
function icon(key,size=17){
 return '<svg width="'+size+'" height="'+size+'" viewBox="0 0 24 24" fill="'+(key==='play'?'currentColor':'none')+'" stroke="currentColor" stroke-width="1.85" stroke-linejoin="round" stroke-linecap="round" aria-hidden="true"><path d="'+symbols[key]+'"/></svg>';
}
document.querySelectorAll('[data-i]').forEach(el=>el.outerHTML=icon(el.dataset.i,el.closest('h2')?20:17));
const jobs={alg1:['算法 1','多观测压缩'],alg2:['算法 2','极小诊断枚举'],alg3:['算法 3','自适应分割'],mocd:['MOCD','完整诊断']};
$('actions').innerHTML=Object.entries(jobs).map(([key,[label,note]])=>
 '<div class="run-card '+(key==='mocd'?'main':'')+'"><div class="run-row"><button class="run" id="'+key+'">'+icon('play',15)+'运行'+(key==='mocd'?' ':'')+label+'</button><small>'+note+'</small></div>'+
 '<div class="time">'+icon('clock',16)+'用时<output id="t'+key+'" aria-label="'+label+'用时">—</output>秒</div></div>').join('');
const hostBridge=window.mocdHost || window.chrome.webview;
const send=message=>hostBridge.postMessage(message);
const editor=$('source'),bytes=new TextEncoder(),decode=new TextDecoder();
let activeID=0, busy=false,edited=false,programName='',testName='',rows=[],answer=null,chosen=-1,mode='',pending=null;
let customProgram=false,customTests=false;
const fileLimit=65536;
function setHeader(title,badge='',note='',error=false){
 $('heading').textContent=title;$('badge').textContent=badge;$('badge').classList.toggle('error',error);
 $('mode').textContent=note;
}
function message(text,style=''){
 $('output').innerHTML='<div class="message '+style+'">'+escapeText(text)+'</div>';
}
function problem(text){
 setHeader('请检查输入','未完成','',true);message(text,'bad');
}
function lock(flag){
 busy=flag;
 for(const id of [...Object.keys(jobs),'library','openCode','openTests'])$(id).disabled=flag;
 editor.readOnly=flag;
 $('cancel').hidden=!flag;
 $('cancel').disabled=false;
 $('cancel').textContent='停止运行';
 for(const key in jobs)$(key).parentElement.parentElement.classList.toggle('running',flag&&key===mode);
}
function fileLabels(){
 for (let [id,value] of [['fileName',programName+(edited?'  ·  已编辑':'')],['testName',testName]]){
    $(id).textContent=value||'尚未导入';$(id).title=value;
 }
}
function toNum(s,line){
 if(!/^[+-]?\d+$/.test(s))throw Error('第 '+line+' 行有非整数内容。每行示例  3 5 8 -> 8');
 const x=Number(s);
 if(!Number.isSafeInteger(x)||x< -2147483648||x>2147483647)throw Error('第 '+line+' 行存在超出 32 位有符号整数范围的数。');
 return x;
}
// TXT 每行一个观测，最后一个数为理论输出。允许中英文逗号、制表符和显式箭头。
function parseTests(text){
 const data=[];let width=-1;
 for(let [index,raw] of text.replace(/^\uFEFF/,'').replace(/\r\n?/g,'\n').split('\n').entries()){
   const line=index+1;
   let s=raw.replace(/(?:#|\/\/).*$/,'').trim();
   if(!s)continue;
   if(!data.length&&/(?:理论输出|期望输出|expected|output)\s*$/i.test(s)&&!/\d\s*(?:->|=>|→|:|：)/.test(s))continue;
   s=s.replace(/^(?:输入|input)\s*[:：=]?\s*/i,'').replace(/\s*(?:理论输出|期望输出|输出|expected|output)\s*[:：=]?\s*/i,' -> ');
   const halves=s.split(/\s*(?:->|=>|→|\||:|：)\s*/);
   if(halves.length>2||halves.length===2&&(!halves[1]||/[\s,，]/.test(halves[1])))
     throw Error('第 '+line+' 行只能有一个理论输出。');
   let left=halves[0].trim().replace(/^[（(](.*)[）)]$/,'$1').trim();
   if(/^[,，]|[,，]$|[,，]\s*[,，]/.test(left))throw Error('第 '+line+' 行缺少输入值。');
   const row=left?left.split(/[\s,，]+/):[];
   if(halves.length===2)row.push(halves[1]);
   if(!row.length||row.length>33)throw Error('第 '+line+' 行需要至多 32 项输入和一个理论输出。');
   if(width!==-1&&width!==row.length)throw Error('第 '+line+' 行的输入数量与上一组不同。');
   width=row.length;
   data.push(row.map(v=>toNum(v,line)));
   if(data.length>64)throw Error('一个测试文件最多 64 组。');
 }
 if(!data.length)throw Error('测试文件没有有效数据。每行示例  3 5 8 -> 8');
 return data;
}
function table(){
 const actual=answer?.actual||[];let passed=0;
 $('records').innerHTML=rows.map((r,i)=>{
   const seen=i<actual.length,ok=seen&&String(r.at(-1))===actual[i];
   if(ok)passed++;
   const state=seen?'<span class="symbol '+(ok?'good':'bad')+'">'+icon(ok?'ok':'fail',14)+(ok?'通过':'失败')+'</span>':'<span class="idle">待运行</span>';
   return '<tr><td>'+(i+1)+'</td><td>'+(r.slice(0,-1).join(', ')||'无参数')+'</td><td>'+r.at(-1)+'</td><td class="'+(seen?(ok?'good':'bad'):'idle')+'">'+escapeText(seen?actual[i]:'—')+'</td><td>'+state+'</td></tr>';
 }).join('');
 $('inputTitle').textContent='输入'+(answer?.params?.length?' ('+answer.params.join(', ')+')':'');
 $('empty').hidden=rows.length>0;
 $('total').textContent='共 '+rows.length+' 组测试';
 $('score').innerHTML=actual.length?'<span class="good">通过 '+passed+'</span><span class="bad">失败 '+(actual.length-passed)+'</span>':'';
}
function sync(){
 const pre=$('paint');pre.style.width=editor.clientWidth+'px';pre.style.height=editor.clientHeight+'px';
 pre.scrollTop=$('gutter').scrollTop=editor.scrollTop;pre.scrollLeft=editor.scrollLeft;
 const prefix=editor.value.slice(0,editor.selectionStart).split('\n');
 $('position').textContent='行 '+prefix.length+'，列 '+(prefix.at(-1).length+1)+'　·　可编辑';
}
new ResizeObserver(sync).observe(editor);
editor.onclick=editor.onkeyup=editor.onscroll=sync;
function syntax(s){
 let result='',p=0;
 const re=/\/\/[^\n]*|\/\*[\s\S]*?\*\/|"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'|\b(?:int|bool|if|else|return|true|false|using|namespace|const|void|include)\b|\b\d+\b/g;
 for(const t of s.matchAll(re)){
    const cls=/^\d/.test(t[0])?'literal':/^[/'"]/.test(t[0])?'comment':'kw';
    result+=escapeText(s.slice(p,t.index))+'<span class="'+cls+'">'+escapeText(t[0])+'</span>';
    p=t.index+t[0].length;
 }
 return result+escapeText(s.slice(p));
}
// libclang 使用 UTF-8 字节偏移。按源位置转换，包含中文注释也能准确选中同一行的不同语句。
function offsets(){
 const raw=bytes.encode(editor.value);let cursor=0,offset=0;
 for(const loc of answer.locations){
   loc.start=offset+decode.decode(raw.subarray(cursor,loc.begin)).length;
   loc.stop=loc.start+loc.text.length;
   cursor=loc.end;offset=loc.stop;
 }
}
function paint(){
 const text=editor.value,marks=new Set(answer?.results?.flat()||[]);
 const selected=chosen<0?marks:new Set(answer.results[chosen]);
 const colors={};let html='',pos=0;
 for(const loc of answer?.locations||[]){
   if(!marks.has(loc.id))continue;
   const cls=selected.has(loc.id)?'hot':'other';
   for(let i=loc.line;i<loc.line+loc.text.split('\n').length;i++)if(colors[i]!=='hot')colors[i]=cls;
   html+=syntax(text.slice(pos,loc.start))+'<span class="'+cls+'">'+escapeText(text.slice(loc.start,loc.stop))+'</span>';
   pos=loc.stop;
 }
 $('paint').innerHTML=html+syntax(text.slice(pos))+'\n';
 $('gutter').innerHTML=text.split('\n').map((_,i)=>'<div class="'+(colors[i+1]||'')+'">'+(i+1)+'</div>').join('')+'<div>&nbsp;</div>';
 $('legend').innerHTML=marks.size?(chosen<0?'<span class="bad">● 可疑语句</span>':'<span class="bad">● 当前诊断</span><span class="amber">● 其他候选</span>'):'32 位整数';
 sync();
}
function invalidate(){
 answer=null;chosen=-1;
 for(const key in jobs){$('t'+key).textContent='—';$('t'+key).parentElement.title=''}
 fileLabels();paint();table();
 setHeader('诊断结果');
 if(!editor.value.trim())message('请导入待诊断程序 TXT。');
 else if(!rows.length)message('请导入与该程序对应的测试 TXT。');
 else message('选择一个算法查看该阶段的结果，或点击「运行 MOCD」完成故障诊断。');
}
editor.oninput=()=>{edited=true;activeID=0;invalidate()};
editor.onkeydown=e=>{
 if(e.key==='Tab'&&!busy){e.preventDefault();editor.setRangeText('    ',editor.selectionStart,editor.selectionEnd,'end');editor.oninput()}
};
function writeTime(key,seconds,where){
 if(!Number.isFinite(seconds)||seconds<0)return;
 const field=$('t'+key);
 field.textContent=seconds>0&&seconds<0.000001?'<0.000001':seconds.toFixed(6);
 field.parentElement.title=where+' · '+seconds.toPrecision(7)+' 秒';
}
function run(key){
 if(busy||!jobs[key])return;
 if(!editor.value.trim())return problem('请先导入程序 TXT。');
 if(bytes.encode(editor.value).length>fileLimit)return problem('程序超过 64 KiB。');
 if(!rows.length)return problem('请先导入测试 TXT，或从样例库选择完整的程序和测试。');
 mode=key;chosen=-1;answer=null;table();paint();lock(true);
 const title=jobs[key][0];setHeader(title+' · 正在运行');
 message('正在处理 '+rows.length+' 组测试，请稍候。');
 for(const k in jobs)if(key==='mocd'||k===key){$('t'+k).textContent='…';$('t'+k).parentElement.title=''}
 const lang=/\.c$/i.test(programName)||/\b_Bool\b/.test(editor.value)?'c':'cpp';
 send(['program 60',key+' '+lang+' 32 5 0.25 0.1 1 1 1 1','-',rows.length,...rows.map(r=>r.join(' ')),editor.value].join('\n'));
}
for(const key in jobs)$(key).onclick=()=>run(key);
$('cancel').onclick=()=>{$('cancel').disabled=true;$('cancel').textContent='正在停止';send('cancel')};
window.addEventListener('keydown',e=>{
 if(e.ctrlKey&&e.key==='Enter'&&!document.querySelector('dialog[open]')){e.preventDefault();run('mocd')}
});
const loc=id=>answer.locations.find(item=>item.id===id);
function showResult(){
 const v=answer,body=$('output');body.scrollTop=0;
 if(mode==='alg1'){
   setHeader('压缩结果','已完成','算法 1 · 多观测压缩');
   body.innerHTML='<div class="summary">处理 '+rows.length+' 组观测，共 '+v.gates+' 个布尔门。可继续运行算法 2、算法 3 或 MOCD。</div><div class="miniStats">'+
     [['原始子句',v.full],['压缩后子句',v.compressed],['复用次数',v.reused],['保留原约束次数',v.fallback]].map(([n,x])=>'<div>'+n+'<b>'+x+'</b></div>').join('')+'</div>';
   return;
 }
 if(mode==='alg3'){
   setHeader('分割判定','已完成','算法 3 · 自适应分割');
   const desc='自然分量 '+v.parts+' 个，采用分割 '+v.split+' 个。连接变量上限为 5。';
   // 合并判定完全相同的分量，将选出连接集的分量排在前面。
   const groups=new Map();
   v.plans.forEach((p,i)=>{
     const key=JSON.stringify(p);
     if(!groups.has(key))groups.set(key,{p,ids:[]});
     groups.get(key).ids.push(i+1);
   });
   const plans=[...groups.values()].sort((a,b)=>Number(!!b.p.chosen.length)-Number(!!a.p.chosen.length));
   body.innerHTML='<div class="summary">'+desc+'</div>'+plans.map(({p,ids})=>{
     const label=ids.length===1?'分量 '+ids[0]:ids.length+' 个分量';
     const mandatory=p.exit===1?'':'必选变量 '+p.mandatory+' 个　';
     const w=p.chosen.length?'{'+p.chosen.map(escapeText).join(', ')+'}':'∅';
     return '<div class="plan"><b title="分量编号 '+ids.join(', ')+'">'+label+'</b>　'+mandatory+'连接集 W = '+w+'　<span class="good">第 '+String(p.exit).padStart(2,'0')+' 行</span>　'+escapeText(p.reason)+'</div>';
   }).join('');
   if(!v.plans.length)message('当前公式没有需要判定的分量。');
   return;
 }
 const ds=v.results;
 setHeader('诊断结果','原式复核通过',jobs[mode][0]+' · '+jobs[mode][1]);
 if(!ds.length){message('没有可行诊断。请核对输入、理论输出和程序输出方式。','bad');return}
 if(!ds[0].length){message('全部 '+rows.length+' 组测试通过。本次唯一的极小诊断为空集，无需放松任何语句。','good');return}
 body.innerHTML='<div class="summary"><b>'+ds.length+' 组子集极小诊断</b><span>'+new Set(ds.flat()).size+' 处可疑语句</span>'+(v.split?'<span>分割 '+v.split+' 个分量</span>':'')+'<span>点击诊断定位代码，再次点击显示全部</span></div>'+
   '<div class="diagnoses">'+ds.map((ids,i)=>'<button class="candidate" data-d="'+i+'" aria-pressed="false"><b>D'+(i+1)+'</b><span><code>{'+ids.map(escapeText).join(', ')+'}</code><small>第 '+ids.map(id=>loc(id).line).join('、')+' 行 · '+ids.map(id=>escapeText(loc(id).kind)).join('、')+'</small></span>'+icon('right',16)+'</button>').join('')+'</div>';
}
$('output').onclick=e=>{
 const btn=e.target.closest('[data-d]');if(!btn||busy||!answer)return;
 chosen=chosen===Number(btn.dataset.d)?-1:Number(btn.dataset.d);
 for(const b of document.querySelectorAll('[data-d]')){
   const current=+b.dataset.d===chosen;b.classList.toggle('chosen',current);b.setAttribute('aria-pressed',current);
 }
 paint();
 if(chosen>=0){
    const first=loc(answer.results[chosen][0]);editor.setSelectionRange(first.start,first.start);
    editor.scrollTop=Math.max(0,(first.line-1)*parseFloat(getComputedStyle(editor).lineHeight)-editor.clientHeight/2+24);
    editor.scrollLeft=Math.max(0,(first.start-editor.value.lastIndexOf('\n',first.start-1)-1)*9-editor.clientWidth/2);sync();
 }
};
hostBridge.addEventListener('message',e=>{
 const v=e.data;if(!v.sourceJob)return;
 lock(false);
 if(v.error){
    for(const k in jobs)if($('t'+k).textContent==='…')$('t'+k).textContent='—';
    setHeader('本次运行未完成','',jobs[mode][0]);message(v.error,'bad');return;
 }
 answer=v;offsets();table();paint();
 if(mode==='mocd'){
   for(const i of [1,2,3])writeTime('alg'+i,v['seconds'+i],'MOCD 本次运行中算法 '+i+' 的独立耗时');
   writeTime('mocd',v.secondsMOCD,'完整流程');
 }else writeTime(mode,v['seconds'+mode.at(-1)],jobs[mode][0]+' 单独运行');
 showResult();
});
// 选择案例时将程序和测试作为一对更新，编辑或换文件后清除所有旧指标。
function replaceCode(next){
 if(!edited){next();return}
 pending=next;$('confirm').showModal();
}
$('replace').onclick=()=>{$('confirm').close();const fn=pending;pending=null;fn?.()};
for(const b of document.querySelectorAll('.close'))b.onclick=()=>b.closest('dialog').close();
$('help').onclick=()=>$('manual').showModal();
const num=id=>String(id).padStart(3,'0');
function useExample(id){
 const item=cases.find(x=>x.id===id);if(!item)return;
 activeID=id;customProgram=customTests=edited=false;
 const stem=num(id)+'_'+item.title;
 programName=stem+'_程序.txt';testName=stem+'_测试.txt';
 editor.value=item.code;editor.setSelectionRange(0,0);editor.scrollTop=editor.scrollLeft=0;
 rows=parseTests(item.tests);invalidate();
}
$('count').textContent=cases.length;
for(const s of new Set(cases.map(c=>c.group)))$('group').add(new Option(s,s));
function filter(){
 const q=$('search').value.trim().toLowerCase(),g=$('group').value;
 const filtered=cases.filter(c=>(!g||c.group===g)&&[num(c.id),c.title,c.group].join(' ').toLowerCase().includes(q));
 $('list').innerHTML=filtered.map(c=>'<button class="'+(c.id===activeID?'current':'')+'" data-id="'+c.id+'"><small>'+num(c.id)+'</small><b>'+escapeText(c.title)+'</b><em>'+escapeText(c.group)+'</em><i>变体 '+c.variant+'</i></button>').join('')||'<div id="emptySearch" class="info">没有匹配的样例。</div>';
 $('found').textContent='共 '+filtered.length+' 组';
 $('list').scrollTop=0;
}
$('search').oninput=filter;$('group').onchange=filter;
$('library').onclick=()=>{
 $('search').value=$('group').value='';filter();$('samples').showModal();
 $('list').querySelector('.current')?.scrollIntoView({block:'center'});
};
$('list').onclick=e=>{
 const btn=e.target.closest('[data-id]');if(!btn)return;
 $('samples').close();replaceCode(()=>useExample(+btn.dataset.id));
};
$('openCode').onclick=()=>$('pickCode').click();
$('openTests').onclick=()=>$('pickTests').click();
function sampleKey(file){
 const m=file.match(/^(\d{3}_.+)_(程序|测试)\.txt$/);
 return m?m[1]:'';
}
async function importFile(file,code){
 if(!file||busy)return;
 try{
   if(file.size>fileLimit)throw Error('单个文件最大 64 KiB。');
   if(!file.size)throw Error('文件为空，请重新选择。');
   if(!(code?/\.(txt|c|cc|cpp|cxx)$/i:/\.(txt|csv)$/i).test(file.name))throw Error('请选择 TXT 文件。');
   const buf=await file.arrayBuffer();if(busy)return;
   const u=new Uint8Array(buf);
   let text;
   if(u[0]===255&&u[1]===254)text=new TextDecoder('utf-16le',{fatal:true}).decode(buf);
   else if(u[0]===254&&u[1]===255)text=new TextDecoder('utf-16be',{fatal:true}).decode(buf);
   else try{text=new TextDecoder('utf-8',{fatal:true}).decode(buf)}
   catch{text=new TextDecoder('gb18030',{fatal:true}).decode(buf)}
   text=text.replace(/\r\n?/g,'\n').replace(/^\uFEFF/,'');
   if(text.includes('\0')||!text.trim())throw Error('请提供非空的纯文本文件。');
   if(bytes.encode(text).length>fileLimit)throw Error('转为 UTF-8 后文件超过 64 KiB。');
   const key=sampleKey(file.name);
   if(code){
     if(key&&file.name.endsWith('_测试.txt'))throw Error('当前选择的是测试 TXT，请用右侧按钮导入。');
     replaceCode(()=>{
       if(!customTests||(key&&sampleKey(testName)&&sampleKey(testName)!==key)){rows=[];testName='';customTests=false}
       programName=file.name;customProgram=true;activeID=0;edited=false;
       editor.value=text;editor.setSelectionRange(0,0);editor.scrollTop=editor.scrollLeft=0;
       invalidate();
     });
   }else{
     if(key&&file.name.endsWith('_程序.txt'))throw Error('当前选择的是程序 TXT，请用左侧按钮导入。');
     const parsed=parseTests(text);
     if(key&&sampleKey(programName)&&sampleKey(programName)!==key&&customProgram)
        throw Error('编号不一致，请选择与 '+sampleKey(programName)+' 匹配的测试 TXT。');
     // 允许先选测试再选程序。用户改用自己的测试时可继续测试当前示例。
     if(!customProgram&&!edited&&key&&sampleKey(programName)!==key){
        editor.value='';programName='';
     }
     rows=parsed;testName=file.name;customTests=true;activeID=0;invalidate();
   }
 }catch(err){problem('未载入 '+file.name+'。'+err.message+' 原有输入保持不变。')}
}
for(const key of ['pickCode','pickTests'])$(key).onchange=()=>{
 const f=$(key).files[0];$(key).value='';return importFile(f,key==='pickCode');
};
window.addEventListener('error',e=>{
 if(verify)send('test JavaScript '+e.message+' @'+e.lineno);
 else {lock(false);problem(e.message)}
});
useExample(1);
run('mocd');
