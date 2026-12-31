// --verify-simple 通过实际 WebView2、文件导入函数和 C++ 子进程执行。
(async function checkSimple(){
  const expect=(v,t)=>{if(!v)throw Error(t)};
  const pause=ms=>new Promise(r=>setTimeout(r,ms));
  async function done(ok=true){
     for(let i=0;busy&&i<1200;++i)await pause(20);
     expect(!busy&&(!ok||answer),'运行未完成 '+$('output').textContent.slice(0,130));
  }
  async function capture(key){
    await pause(245);
    await new Promise(finish=>{
       function received(e){if(e.data.captured){chrome.webview.removeEventListener('message',received);finish()}}
       chrome.webview.addEventListener('message',received);send(key)
    });
  }
  async function file(id,name,text){
    const dt=new DataTransfer();
    dt.items.add(new File([text],name,{type:'text/plain'}));
    $(id).files=dt.files;await $(id).onchange();
  }
  await done();
  expect(cases.length===220,'内嵌样例库数量');
  expect(answer.actual.join()==='5,9,8,2'&&answer.results.length===4,'三数最大值');
  expect(Object.keys(jobs).every(k=>Number($('t'+k).textContent)>0),'四个时间框');
  expect(Math.abs(answer.secondsMOCD-answer.seconds1-answer.seconds2-answer.seconds3)<1e-7,'计时重复');
  await capture('quick');
  document.querySelector('[data-d="2"]').click();
  expect(document.querySelector('#paint .hot').textContent==='max = b'&&document.querySelectorAll('#paint .hot').length===1,'语句跳转');
  $('library').click();expect($('list').children.length===cases.length,'样例库');
  await capture('library');
  $('search').value='200';filter();$('list').firstElementChild.click();
  expect(activeID===200&&!answer&&$('tmocd').textContent==='—','切换样例和重置计时');
  $('mocd').click();await done();
  expect(answer.results.length,'200号样例');
  useExample(201);$('alg3').click();await done();
  expect(answer.mode==='alg3'&&answer.parts===answer.plans.length,'双通道算法3');
  expect(document.querySelectorAll('.plan').length===new Set(answer.plans.map(p=>JSON.stringify(p))).size,'分组判定');
  if(answer.split)expect(document.querySelector('.plan').textContent.includes('W = {'),'显示连接集');
  await capture('quick3');
  await file('pickCode','001_三数最大值_程序.txt',cases[0].code);
  expect(!rows.length,'未重置内置测试');
  await file('pickTests','001_三数最大值_测试.txt',cases[0].tests);
  expect(rows.length===4&&$('fileName').textContent.endsWith('.txt'),'两个 TXT 文件');
  $('alg1').click();await done();
  expect(answer.mode==='alg1'&&answer.compressed===3512&&!answer.results&&$('talg2').textContent==='—','算法1');
  $('alg2').click();await done();
  expect(answer.mode==='alg2'&&answer.results.length===4&&!answer.plans&&$('talg3').textContent==='—','算法2');
  $('alg3').click();await done();
  expect(answer.mode==='alg3'&&answer.plans.length&&!answer.results&&$('tmocd').textContent==='—','算法3');
  $('mocd').click();await done();
  expect(answer.mode==='mocd'&&answer.results.some(d=>d.join()==='c5'),'MOCD');
  editor.value=editor.value.replace('max = b;\n    return','max = c;\n    return');
  editor.oninput();$('mocd').click();await done();
  expect(JSON.stringify(answer.results)==='[[]]'&&!document.querySelector('#paint .hot'),'修复版复核');
  expect(parseTests('3 5 8 8\n输入：3,5,8 理论输出：8\n3，5，8 → 8').every(r=>r.join()==='3,5,8,8'),'格式兼容');
  await file('pickTests','invalid.txt','1 2 -> 2\n3 -> 4');
  expect($('output').textContent.includes('第 2 行')&&rows.length===4,'错误数据');
  useExample(1);
  await file('pickTests','002_测试示例_测试.txt','-7 -> -8\n2 -> 1');
  await file('pickCode','002_测试示例_程序.txt','// 源码\nint sub(int a){return a-1;}');
  $('mocd').click();await done();expect(answer.actual.join()==='-8,1','负数和逆序导入');
  useExample(1);$('mocd').click();$('cancel').click();await done(false);
  expect(!answer&&$('output').textContent.includes('已停止'),'取消');
  send('test PASS');
})().catch(e=>send('test '+String(e.message)));
