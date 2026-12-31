// 程序定位页与原论文算例隔离。修改任何输入后立即清除过期的结果和颜色。
const sourceUI=(()=>{
 const editor=$('editorV'), pane=$('sourcePane'), rows=$('testRows'), right=$('srcRight');
 const history=[], trusted=new Set(), encoder=new TextEncoder(), decoder=new TextDecoder();
 let job=false, panel='result', selected=-1, model=null, changed=false, last='', pending=null;
 const options=['bitSrc','smaxSrc','epsSrc','tauSrc','compressSrc','reuseSrc','naturalSrc','adaptSrc','limitSrc'];
 const settings=()=>options.map(id=>$(id).type==='checkbox'? +$(id).checked:$(id).value);
 function apply(s){options.forEach((id,i)=>{const x=$(id);if(x.type==='checkbox')x.checked=!!+s[i];else x.value=s[i]})}
 const active=()=>!pane.hidden, ready=()=>!!model?.results;
 function notice(s=''){$('srcNotice').hidden=!s;$('srcNotice').textContent=s}
 function status(s){$('runBadge').innerHTML=badge(esc(s))}
 function lock(on){
   job=on;
   for(const b of pane.querySelectorAll('button,input,select,textarea'))b.disabled=on;
   $('workspace').disabled=$('walk').disabled=on;
   $('stopSrc').hidden=!on;$('stopSrc').disabled=false;$('solveSrc').hidden=on;
   $('srcReport').disabled=on||!ready();
   if(on)status('正在分析…');
 }
 function openPage(){
   if(busy)return;
   pane.hidden=false;$('lesson').hidden=$('desk').hidden=$('save').hidden=true;
   $('locate').classList.add('active');$('walk').classList.remove('active');$('workspace').classList.remove('active');
   sync();
 }
 $('locate').onclick=openPage;
 for(const name of ['workspace','walk']){
   const previous=$(name).onclick;
   $(name).onclick=()=>{
     if(job||busy)return;
     pane.hidden=true;$('locate').classList.remove('active');
     if(name==='walk'&&!lesson)$('desk').hidden=false;
     previous();
     
   };
 }
 window.addEventListener('keydown',e=>{
   if(!active()||job||pane.querySelector('dialog[open]'))return;
   if(e.ctrlKey&&e.key==='Enter'){e.preventDefault();launch()}
   if(e.ctrlKey&&e.key.toLowerCase()==='s'){e.preventDefault();$('saveSrc').click()}
 });
 function sync(){
   const pre=$('paintV');
   pre.style.width=editor.clientWidth+'px';pre.style.height=editor.clientHeight+'px';
   pre.scrollTop=$('gutterV').scrollTop=editor.scrollTop;pre.scrollLeft=editor.scrollLeft;
   const lines=editor.value.slice(0,editor.selectionStart).split('\n');
   $('srcCursor').textContent='行 '+lines.length+'，列 '+(lines.at(-1).length+1);
 }
 new ResizeObserver(sync).observe(editor);editor.onscroll=editor.onkeyup=editor.onclick=sync;
 function color(s){
   const re=/\/\/[^\n]*|\/\*[\s\S]*?\*\/|"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'|\b(?:int|bool|if|else|return|true|false|using|namespace|const|void|include)\b|\b\d+\b/g;
   let r='',p=0;
   for(const t of s.matchAll(re)){
      const c=/^\d/.test(t[0])?'numV':/^[/'"]/.test(t[0])?'commentV':'kw';
      r+=esc(s.slice(p,t.index))+'<span class="'+c+'">'+esc(t[0])+'</span>';p=t.index+t[0].length;
   }
   return r+esc(s.slice(p));
 }
 // Clang 提供 UTF-8 字节范围，先转换到编辑器 UTF-16 偏移，支持中文注释与同一行多条语句。
 function offsets(a){
   const bytes=encoder.encode(editor.value);let first=0,cp=0;
   for(const l of a.locations){
     l.start=cp+decoder.decode(bytes.subarray(first,l.begin)).length;
     l.stop=l.start+l.text.length;first=l.end;cp=l.stop;
   }
 }
 function paint(){
   const s=editor.value,all=new Set(model?.results?.flat()||[]), chosen=new Set(selected<0?all:model.results[selected]);
   let html='',pos=0;const colors={};
   for(const l of model?.locations||[]){
     if(!all.has(l.id))continue;
     let cls=chosen.has(l.id)?'hot':'warm';
     for(let i=l.line;i<l.line+l.text.split('\n').length;i++)if(colors[i]!=='hot')colors[i]=cls;
     html+=color(s.slice(pos,l.start))+'<span class="'+cls+'">'+esc(s.slice(l.start,l.stop))+'</span>';pos=l.stop;
   }
   $('paintV').innerHTML=html+color(s.slice(pos))+'\n';
   $('gutterV').innerHTML=s.split('\n').map((_,i)=>'<div class="'+(colors[i+1]||'')+'">'+(i+1)+'</div>').join('')+'<div>&nbsp;</div>';
   $('srcKey').innerHTML=!all.size?'可直接编辑':selected<0?'<span class="srcRed">● 可疑语句</span>':'<span class="srcRed">● 当前诊断</span><span class="srcGold">● 其他候选</span>';
   $('srcInfo').textContent=(model?model.fn+'  ·  '+model.locations.length+' 条语句  ·  ':'')+settings()[0]+' 位  ·  UTF-8';
   sync();
 }
 function jump(loc){
   if(!loc)return;
   editor.setSelectionRange(loc.start,loc.start);
   editor.scrollTop=Math.max(0,(loc.line-1)*parseFloat(getComputedStyle(editor).lineHeight)-editor.clientHeight/2+22);
   const col=loc.start-editor.value.lastIndexOf('\n',loc.start-1)-1;
   editor.scrollLeft=Math.max(0,col*9-editor.clientWidth*.55);sync();
 }
 function add(input='',expected=''){
   if(rows.children.length>=64)return toast('最多 64 组测试');
   const row=document.createElement('tr');
   row.innerHTML='<td></td><td><input aria-label="输入" placeholder="输入整数"></td><td><input aria-label="期望输出"></td><td></td><td></td><td><button title="删除测试" aria-label="删除测试">×</button></td>';
   row.cells[1].firstChild.value=input;row.cells[2].firstChild.value=expected;
   row.querySelector('button').onclick=()=>{row.remove();if(!rows.children.length)add();invalidate()};
   rows.append(row);return row;
 }
 const values=()=>[...rows.children].map(r=>[r.cells[1].firstChild.value.trim(),r.cells[2].firstChild.value.trim()]);
 const parts=s=>s?s.split(/[\s,，]+/):[];
 const passed=i=>model.actual[i]===String(Number(rows.children[i].cells[2].firstChild.value));
 function table(){
   let pass=0;
   [...rows.children].forEach((r,i)=>{
     r.cells[0].textContent=i+1;
     r.cells[3].textContent=model?.actual?.[i]??'—';
     r.cells[3].className=!ready()?'':passed(i)?'srcGreen':'srcRed';
     r.cells[4].innerHTML=!ready()?'待测试':passed(i)?'<span class="srcGreen">✓ 通过</span>':'<span class="srcRed">× 失败</span>';
     if(ready()&&passed(i))++pass;
   });
   $('srcInputs').textContent='输入'+(model?'  ('+model.params.join(', ')+')':'');
   $('testCount').innerHTML=ready() ? '<span class="srcGreen">'+pass+' 通过</span><span class="srcRed">'+(rows.children.length-pass)+' 失败</span>':rows.children.length+' 组';
 }
 function invalidate(code=false,dirty=true){
   if(code){model=null;trusted.clear()}
   else if(model){model={...model,results:null,actual:null,trace:'',formula:''}}
   if(dirty)changed=true;
   selected=-1;notice();paint();table();render();status('待运行');
 }
 editor.oninput=()=>invalidate(true);
 editor.onkeydown=e=>{
   if(e.key==='Tab'){e.preventDefault();editor.setRangeText('    ',editor.selectionStart,editor.selectionEnd,'end');invalidate(true)}
 };
 rows.oninput=()=>invalidate();
 $('langSrc').onchange=()=>invalidate(true);
 $('addTest').onclick=()=>{const tr=add();if(tr){invalidate();tr.cells[1].firstChild.focus()}};
 function paramsText(){const s=settings();return '位宽 '+s[0]+'   smax '+s[1]+'   ε '+s[2]+'   τ '+s[3]+'   时限 '+s[8]+' s\n'+['区域压缩','跨观测复用','自然分解','自适应分割'].map((v,i)=>v+((+s[i+4]&&(i!==1||+s[4]))?' 开':' 关')).join('   ')}
 function launch(mode='run'){
    if(job||busy)return;
    const src=editor.value;
    try{
      if(!src.trim()||encoder.encode(src).length>65536||src.includes('\0'))throw Error('请提供非空的 C/C++ 源码，最多 64 KiB');
      const lines=mode==='inspect'?[]:values().map(([x,y],i)=>{
        if(/(^[,，]|[,，]$|[,，]\s*[,，])/.test(x))throw Error('测试 '+(i+1)+' 缺少输入值');
        const v=[...parts(x),y];
        if(v.length>33||v.some(z=>!/^[-+]?\d+$/.test(z)||z.length>16))throw Error('测试 '+(i+1)+' 请输入完整的十进制整数，最后一列为期望值');
        return v.join(' ');
      });
      const opts=settings(),limit=opts.pop();
      invalidate(false,false);
      lock(true);
      send(['program '+limit,[mode,$('langSrc').value,...opts].join(' '),[...trusted].join(' ')||'-',lines.length,...lines,src].join('\n'));
    }catch(e){notice(e.message);lock(false)}
 }
 $('inspectSrc').onclick=()=>launch('inspect');$('solveSrc').onclick=()=>launch();
 $('stopSrc').onclick=()=>send('cancel');
 function location(id){return model.locations.find(l=>l.id===id)}
 function resultView(){
    if(!ready())return '<h3>开始一次诊断</h3><p>导入或粘贴单个函数，填写测试输入和期望输出，再点击「开始诊断」或按 Ctrl + Enter。</p><div class="srcBanner">可先解析程序，核对参数和组件映射。若已确定某条语句无误，可在「语句映射」将其设为可信。</div>';
    const ds=model.results,fail=model.actual.filter((v,i)=>!passed(i)).length,all=new Set(ds.flat());
    let s='<div class="srcStats">'+[['失败测试',fail+' / '+rows.children.length],['子集极小诊断',ds.length],['可疑语句',all.size]].map(([a,b])=>'<div>'+a+'<b>'+b+'</b></div>').join('')+'</div>';
    if(!ds.length)return s+'<div class="srcBanner bad">没有可行诊断 ∅。请检查期望值、输入输出方式及可信语句限制。</div>';
    if(!all.size)return s+'<div class="srcBanner">所有测试均已通过。唯一的子集极小诊断是空集 ∅，无需放松任何语句。</div><p>该结论只适用于本次测试和建模范围。</p>';
    s+='<div class="srcLine"><h3>候选诊断</h3><button class="link" id="allSrc">显示全部</button></div><p>点击一组诊断定位源码。组内语句共同解释所有测试，组与组之间是不同的可能原因。</p>';
    s+=ds.map((d,i)=>'<button data-diag="'+i+'" class="srcChoice '+(i===selected?'selected':'')+'"><strong>D'+(i+1)+'</strong><span>'+d.map(id=>{
      let l=location(id);return '<small>第 '+l.line+' 行 · '+id+' · '+l.kind+'</small><code>'+esc(l.text)+'</code>';
    }).join('')+'</span><span class="spacer"></span>'+icon('right',15)+'</button>').join('');
    return s+'<div class="srcBanner">标红表示可疑。请结合程序意图核对，修改后重新运行全部测试。</div>';
 }
 function mapView(){
    if(!model)return '<p>先点击「解析程序」查看源语句与故障变量的映射。</p>';
    return '<h3>语句与故障变量</h3><p>点击语句跳转。仅对已确认正确的语句勾选“可信”，再重新诊断。所有测试共用相同的组件标识。</p>'+model.locations.map(l=>'<label class="srcMap"><button data-line="'+l.id+'"><small>第 '+l.line+' 行 · b_'+l.id+' · '+l.kind+'</small><code>'+esc(l.text)+'</code></button>可信<input type="checkbox" aria-label="信任 '+l.id+'" data-hard="'+l.id+'" '+(trusted.has(l.id)?'checked':'')+'></label>').join('');
 }
 function stats(){return '布尔门 '+model.gates+'   原始子句 '+model.full+' → '+model.compressed+'\n复用 '+model.reused+' 次   保留原约束 '+model.fallback+' 次\n处理分量 '+model.parts+'   执行分割 '+model.split+'   分支 '+model.branches+'\n算法 1 用时 '+model.ms1+' ms   算法 2（含算法 3）用时 '+model.ms2+' ms\n原式复核 '+model.ms3+' ms   引擎总耗时 '+model.elapsed+' ms'}
 function traceView(){
    if(!model)return '<p>解析后查看布尔 SSA，运行诊断后查看算法过程。</p>';
    return '<div class="srcBanner" style="white-space:pre-wrap">'+esc(paramsText())+(ready()?'\n'+esc(stats()):'')+'</div><div class="srcLine"><button class="outline" data-log="trace">运行记录</button><button class="outline" data-log="ssa">布尔 SSA</button><button class="outline" data-log="formula">求解 CNF</button></div><pre class="log" id="srcLog">'+esc(model.trace||model.ssa)+'</pre>';
 }
 function render(){
   $('srcReport').disabled=!ready();
   $('srcDuration').textContent=ready()?'引擎用时 '+model.elapsed+' ms  ·  '+trusted.size+' 条可信语句':'Ctrl + Enter 运行';
   for(const b of $('srcTabs').children)b.classList.toggle('active',b.dataset.panel===panel);
   if(panel==='history'){
     right.innerHTML='<h3>本窗口最近 10 次运行</h3><p>点击记录恢复程序、测试与参数。关闭窗口会清空历史。</p>'+history.map((h,i)=>'<button class="srcChoice" data-history="'+i+'"><strong>'+(i+1)+'</strong><span>'+esc(h.name)+' · '+h.time+'<small>'+h.values.length+' 组测试 · '+h.model.results.length+' 组诊断 · '+h.model.elapsed+' ms</small></span></button>').join('');
   }else right.innerHTML=panel==='map'?mapView():panel==='trace'?traceView():resultView();
 }
 $('srcTabs').onclick=e=>{let tab=e.target.dataset.panel;if(tab){panel=tab;render();right.scrollTop=0}};
 right.onclick=e=>{
   const b=e.target.closest('button');if(!b||job)return;
   const t=b.dataset;
   if(t.diag!==undefined||b.id==='allSrc'){
     selected=t.diag===undefined?-1:Number(t.diag);paint();render();
     if(selected>=0)jump(location(model.results[selected][0]));
   }
   if(t.line){e.preventDefault();jump(location(t.line));editor.focus()}
   if(t.log)$('srcLog').textContent=model[t.log]||'运行诊断后生成';
   if(t.history!==undefined)replace(()=>restore(history[+t.history]));
 };
 right.onchange=e=>{let c=e.target.dataset.hard;if(c){if(e.target.checked)trusted.add(c);else trusted.delete(c);invalidate(false,false)}};

 function snapshot(){return {model,name:$('srcName').textContent,lang:$('langSrc').value,code:editor.value,opts:settings(),values:values(),hard:[...trusted],time:new Date().toLocaleTimeString()}}
 function restore(h){
   apply(h.opts);loadText(h.name,h.code,h.lang,h.values);
   model=h.model;h.hard.forEach(id=>trusted.add(id));changed=true;
   status('历史记录');paint();table();render();
 }
 window.chrome.webview.addEventListener('message',e=>{
   const a=e.data;if(!a.sourceJob)return;
   lock(false);
   if(a.error){notice(a.error);status('未完成');return}
   model=a;offsets(a);selected=-1;panel=ready()?'result':'map';
   status(ready()?'原式复核通过':'解析完成');
   if(ready()){history.unshift(snapshot());history.length=Math.min(10,history.length)}
   paint();table();render();right.scrollTop=0;
 });
 function replace(fn){
   if(!changed){fn();return}
   pending=fn;$('replaceSrc').showModal();
 }
 $('keepSrc').onclick=()=>$('replaceSrc').close();
 $('confirmSrc').onclick=()=>{$('replaceSrc').close();pending?.();pending=null};
 function parseCSV(text){
   const lines=text.trim().split(/\r?\n/).filter(s=>s.trim());
   if(lines.length&&/(?:expected|output|期望|预期)/i.test(lines[0]))lines.shift();
   if(!lines.length||lines.length>64)throw Error('CSV 需要 1 至 64 组测试，最后一列为期望输出');
   let n;
   return lines.map((s,i)=>{
     const cells=s.replace(/"/g,'').trim().split(/\s*[,，]\s*|\s+/);
     n??=cells.length;
     if(cells.some(x=>!/^[-+]?\d+$/.test(x))||cells.length!==n)throw Error('CSV 数据行 '+(i+1)+' 的列数或数值有误');
     return [cells.slice(0,-1).join(', '),cells.at(-1)];
   });
 }
 function loadText(name,code,lang,tests){
   panel='result';$('srcName').textContent=name;$('langSrc').value=lang;
   editor.value=code.replace(/\r\n?/g,'\n').replace(/^\uFEFF/,'');editor.scrollTop=editor.scrollLeft=0;
   editor.setSelectionRange(0,0);rows.innerHTML='';tests.forEach(v=>add(...v));
   changed=false;invalidate(true,false);
 }
 function example(){apply(['32','5','0.25','0.1',1,1,1,1,'60']);loadText('max3.cpp',sampleSource,'cpp',parseCSV(sampleCSV));launch()}
 $('demoSrc').onclick=()=>replace(example);
 $('newSrc').onclick=()=>replace(()=>{loadText('untitled.cpp','','cpp',[['','']]);editor.focus()});
 $('openSrc').onclick=()=>$('pickSrc').click();
 $('importCSV').onclick=()=>$('pickCSV').click();
 for(const id of ['pickSrc','pickCSV'])$(id).onchange=async()=>{
   const file=$(id).files[0];$(id).value='';if(!file)return;
   try{
     if(file.size>65536)throw Error('文件最大 64 KiB');
     const bytes=await file.arrayBuffer();let s;
     try{s=new TextDecoder('utf-8',{fatal:true}).decode(bytes)}
     catch{s=new TextDecoder('gb18030',{fatal:true}).decode(bytes)}
     if(job)return;
     if(s.includes('\0'))throw Error('请使用 UTF-8 文本文件');
     if(id==='pickSrc'){
       if(!/\.(c|cc|cpp|cxx)$/i.test(file.name))throw Error('请选择 .c 或 .cpp 源程序');
       replace(()=>{loadText(file.name,s,/\.c$/i.test(file.name)?'c':'cpp',[['','']]);launch('inspect')});
     }else{
       const tests=parseCSV(s);
       replace(()=>{rows.innerHTML='';tests.forEach(v=>add(...v));invalidate();panel='result';render()});
     }
   }catch(e){notice(e.message)}
 };
 $('saveSrc').onclick=()=>{if(editor.value.trim())send('export '+$('langSrc').value+'\n'+editor.value);else toast('请先输入源码')};
 $('exportCSV').onclick=()=>{
   const a=values().map(([x,y])=>[...parts(x),y]);
   if(a.some(v=>v.length!==a[0].length||v.some(x=>!/^[-+]?\d+$/.test(x))))return toast('请先补全测试数据');
   const title=a[0].slice(1).map((_,i)=>model?.params[i]||'input'+(i+1));
   send('export csv\n'+[title.concat('expected'),...a].map(r=>r.join(',')).join('\r\n'));
 };
 $('srcReport').onclick=()=>{
   if(!ready())return;
   const text=['MOCD Studio V2 · '+$('srcName').textContent,editor.value,paramsText(),stats(),
    '测试输入 → 期望 / 实际',...values().map(([x,y],i)=>x+' → '+y+' / '+model.actual[i]+'  '+(passed(i)?'通过':'失败')),
    '组件映射',...model.locations.map(l=>l.id+' 第 '+l.line+' 行 '+l.text+(trusted.has(l.id)?' [可信]':'')),
    '全部子集极小诊断',model.results.length?model.results.map((d,i)=>'D'+(i+1)+' = '+(d.length?'{'+d.join(', ')+'}':'∅')).join('\n'):'无可行诊断',
    '可疑语句需要结合程序语义确认。',model.trace,model.ssa,model.formula];
   send('export txt\n'+text.join('\n'));
 };
 $('setupSrc').onclick=()=>{last=settings();$('compressSrc').onchange();$('srcSettings').showModal()};
 $('defSrc').onclick=()=>$('sourceForm').reset();
 $('cancelSrc').onclick=()=>$('srcSettings').close();
 $('srcSettings').oncancel=()=>apply(last);
 $('compressSrc').onchange=()=>{$('reuseSrc').disabled=!$('compressSrc').checked};
 $('sourceForm').onreset=()=>{$('reuseSrc').disabled=false};
 $('srcSettings').onclose=()=>{if(last)apply(last)};
 $('sourceForm').onsubmit=e=>{
   e.preventDefault();
   const old=last;last=null;$('srcSettings').close();
   if(settings().join()!==old.join()){if(old[0]!==settings()[0])model=null;invalidate(false,false)}
 };
 if(!selfTest){openPage();example()}
 return {example,get running(){return job},get response(){return model},get history(){return history},parseCSV};
})();
