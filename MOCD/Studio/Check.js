// 在实际 WebView 和 C++ 之间往返测试。只有 --verify-ui 会加载本脚本。
(async function test(){
 const require=(ok,msg)=>{if(!ok)throw Error(msg)};
 const sleep=ms=>new Promise(r=>setTimeout(r,ms));
 const done=async()=>{for(let tries=0;tries<600&&busy;tries++)await sleep(20); require(!busy&&data,'engine did not respond')};
 const capture=async name=>{
   await sleep(220);
   await new Promise(resolve=>{
    function received(e){if(e.data.captured){chrome.webview.removeEventListener('message',received);resolve()}}
    chrome.webview.addEventListener('message',received);send(name);
   });
 };
 function click(q){const b=document.querySelector(q);require(b&&!b.disabled,q);b.click()}
 function choose(id,val){$(id).value=val;$(id).dispatchEvent(new Event('input',{bubbles:true}));$(id).dispatchEvent(new Event('change',{bubbles:true}))}
 const launch=async()=>{click('#run');await done();require(!dirty,'run failed '+$('toast').textContent)};
 await done();
 const root=data.decisions[0];
 require(data.id==='9'&&root.line===11&&root.w[0]==='b_x3'&&root.rho===.84375,'default selection');
 require(data.baseline.direct===33&&data.baseline.split===29&&data.result.length===2,'example9 costs');
 require(data.branches.length===2&&data.result.includes('{x1}')&&data.result.includes('{x2, x3, x4, x5}'),'example9 diagnoses');
 await capture('home');
 for(const x of [2,4,3]){
   click('[data-x="'+x+'"]');require(document.querySelectorAll('.group.over').length===(x===3?0:1),'load '+x);
 }
 click('[data-tab="branch"]');require(document.querySelector('.chip.dim').textContent==='{x1, x3, x4, x5}','superset removal');
 await capture('branches');
 click('[data-tab="log"]');require($('view').innerText.includes('ρ=0.84375'),'trace');
 click('#walk');await done();
 require(lesson&&lesson.real.result.length===2&&lesson.demo.decisions[0].line===11,'lesson');
 for(let k=0;k<10;k++){
   click('#steps [data-step="'+k+'"]');
   require(step===k&&document.querySelector('.code .current span').textContent.trim().length>0,'step '+k);
 }
 for(let k=0;k<12;k++){
   document.querySelectorAll('.pseudo button')[k].click();
   require(document.querySelectorAll('.pseudo button')[k].classList.contains('current'),'pseudo '+k);
 }
 click('#steps [data-step="7"]');await capture('guide');
 click('[data-back]');require($('lesson').hidden,'back');
 choose('tau','.15625');await launch();
 require(data.decisions[0].line===12&&data.decisions[0].w.length===0&&data.branches.length===1,'strict threshold');
 choose('tau','.1');choose('max','0');await launch();require(data.decisions[0].line===8,'budget');
 choose('max','1');choose('eps','.5');await launch();click('[data-x="4"]');require(!document.querySelector('.group.over'),'load equality');
 click('[data-t="0"]');await launch();require(!data.table&&data.decisions[0].dir>0,'local time');
 choose('mode','cost');await launch();require(data.decisions[0].split===29,'cost mode');
 choose('case','7');await done();
 require(data.obs.length===4&&data.count===4&&data.result.length===4&&data.obs[2].steps[0].action==='复用','example7');
 await capture('rounds');
 choose('mode','compress');$('reuse').click();await launch();require(!data.result&&data.obs[2].steps[0].action==='新建','no reuse');
 choose('budget','0');await launch();require(data.rawCount===data.count,'budget fallback');
 for(const [key,n] of [['2',2],['4',1],['8',2],['fig3',4],['shared',2]]){
    choose('case',key);await done();require(data.id===key&&data.result.length===n,'case '+key);
    if(key==='4')require(data.obs[2].steps[2].rejected>0&&data.result[0]==='∅','case4');
    if(key==='8'){
     require(data.branches[0].blocks===0&&data.branches[1].blocks===4,'case8');
     choose('mode','stage');click('[data-t="1"]');await launch();
     require(data.decisions[0].u[0]==='b_s'&&data.decisions[0].line===11,'example8 automatic');
    }
 }
 // 同一算例切换选择方式，不能改变极小诊断族。
 for (const key of ['2','4','7','8','9','fig3','shared']){
    choose('case',key);await done();
    const expected=JSON.stringify(data.result);
    for (const name of ['stage','natural','fixed','cost']){
       choose('mode',name);
       if(name==='stage')click('[data-t="1"]');
       await launch();
       require(data.id===key&&data.mode===name&&JSON.stringify(data.result)===expected,key+' '+name);
    }
 }
 // 使用真实的分析进程测试导入、可疑行高亮、可信标记、修复后重算与历史恢复。
 click('#locate');click('#demoSrc');
 const waitSource=async()=>{for(let i=0;i<1000&&sourceUI.running;++i)await sleep(15);require(!sourceUI.running&&!$('srcNotice').textContent,'程序分析 '+$('srcNotice').textContent)};
 await waitSource();
 require(sourceUI.response.actual.join()==='5,9,8,2'&&sourceUI.response.results.length===4,'故障样例诊断');
 require(document.querySelectorAll('#paintV .hot').length===5,'全部可疑语句');
 await capture('source');
 click('[data-diag="2"]');
 require(document.querySelector('#paintV .hot')?.textContent==='max = b'&&document.querySelectorAll('#paintV .hot').length===1,'第7行定位');
 await capture('selected');
 click('[data-panel="map"]');click('[data-hard="c1"]');click('[data-hard="c6"]');click('#solveSrc');await waitSource();
 require(sourceUI.response.results.length===2,'可信语句');
 $('editorV').value=$('editorV').value.replace('max = b;\n    return','max = c;\n    return');
 $('editorV').dispatchEvent(new Event('input'));click('#solveSrc');await waitSource();
 require(sourceUI.response.actual.join()==='8,9,8,10'&&JSON.stringify(sourceUI.response.results)==='[[]]'&&!document.querySelector('#paintV .hot'),'修正后空诊断');
 await capture('fixed');
 click('[data-panel="history"]');click('[data-history="2"]');click('#confirmSrc');
 require(sourceUI.response.actual[0]==='5','历史恢复');
 // 构造 WebView 文件选择结果，走与“导入程序”和“导入 CSV”相同的处理函数。
 const importText=async(id,name,contents)=>{
   const dt=new DataTransfer();dt.items.add(new File([contents],name,{type:'text/plain'}));
   $(id).files=dt.files;await $(id).onchange();
   if($('replaceSrc').open)click('#confirmSrc');
 };
 await importText('pickSrc','check.c','// 中文注释\n#include <stdio.h>\nint main(){int a;scanf("%d",&a);printf("%d",a-1);return 0;}');
 await waitSource();require(sourceUI.response.params[0]==='a'&&$('langSrc').value==='c','C 源码导入');
 await importText('pickCSV','check.csv','a,expected\n4,4\n-1,-1');
 click('#solveSrc');await waitSource();
 require(sourceUI.response.actual.join()==='3,-2'&&document.querySelector('#paintV .hot')?.textContent==='printf("%d",a-1)','CSV / 中文位置');
 click('#setupSrc');click('#compressSrc');click('#adaptSrc');click('#sourceForm .primary');
 click('#solveSrc');await waitSource();
 require(sourceUI.response.full===sourceUI.response.compressed&&!sourceUI.response.trace.includes('[算法3'),'求解选项');
 click('#solveSrc');click('#stopSrc');
 for(let i=0;i<600&&sourceUI.running;++i)await sleep(15);
 require($('srcNotice').textContent.includes('已停止')&&!document.querySelector('#paintV .hot'),'取消求解');
 click('#workspace');require(!$('desk').hidden,'返回原工作台');
 send('test PASS');
})().catch(e=>send('test '+String(e.message)));
