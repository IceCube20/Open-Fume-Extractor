const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict'),{chromium}=require('playwright');
const root=path.resolve(__dirname,'../..'),src=path.join(root,'OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src');
const ui=fs.readFileSync(path.join(src,'NodeCliWebUi.h'),'utf8'),html=ui.match(/R"HTML\(([\s\S]*?)\)HTML"/)[1],js=ui.match(/R"JS\(([\s\S]*?)\)JS"/)[1];
const shell=fs.readFileSync(path.join(src,'WebShell.inc.h'),'utf8').match(/<style>([\s\S]*?)<\/style>/)[1];
const theme=fs.readFileSync(path.join(src,'WebTheme.h'),'utf8').match(/R"THEME\(([\s\S]*?)\)THEME"/)[1];
const statusHeader=fs.readFileSync(path.join(src,'WebStatus.inc.h'),'utf8').match(/<body>(<header>[\s\S]*?<\/header>)/)[1].replace(/\)HTML" OFE_TRANSPORT_HEADER_HTML R"HTML\(/,'');
const out=path.join(__dirname,'build-checks/node-cli-browser');fs.mkdirSync(out,{recursive:true});
(async()=>{const browser=await chromium.launch({headless:true,executablePath:process.env.OFE_BROWSER_EXECUTABLE});try{
for(const width of [320,390,1440])for(const de of [true,false])for(const light of [false,true]){
 const page=await browser.newPage({viewport:{width,height:960},colorScheme:light?'light':'dark'}),errors=[],requests=[],sessions=new Map(),busy=new Set();let executions=0;
 page.on('pageerror',e=>errors.push(e.message));
 await page.route('http://ofe.test/**',async route=>{const req=route.request(),url=new URL(req.url());
 if(url.pathname==='/cli/nodes')return route.fulfill({contentType:'application/json',body:JSON.stringify([{addr:0,name:'MCU-P4',online:true,supported:true},{addr:32,name:'Fan/IO Testbank',online:true,supported:true},{addr:33,name:'Fan/IO Pro',online:true,supported:true},{addr:34,name:'Legacy node',online:true,supported:false},{addr:64,name:'Display S3',online:true,supported:true},{addr:65,name:'Display P4',online:true,supported:true},{addr:80,name:'Universal RS232',online:true,supported:true},{addr:96,name:'Modbus RTU',online:true,supported:true},{addr:16,name:'JBC FAE',online:true,supported:true},{addr:17,name:'JBC USB',online:true,supported:true},{addr:49,name:'Weller',online:true,supported:true},{addr:66,name:'Display 320x480',online:true,supported:true},{addr:67,name:'Display ST7796',online:true,supported:true},{addr:48,name:'Weller',online:false,supported:false}].map(n=>({...n,output_capacity:n.addr>=64&&n.addr<=67?8192:1024})))});
 if(url.pathname==='/cli/page'){
  const data=Object.fromEntries(new URLSearchParams(req.postData())),id=Number(data.id),offset=Number(data.offset);requests.push(data);
  if(offset===0&&!sessions.has(id)){executions++;sessions.set(id,{text:data.command==='display-help'?Array.from({length:60},(_,i)=>'Display command '+i+' render tile perf ppa refresh timerdiag wifidiag\n').join(''):data.addr==='0'&&data.command==='modules'?Array.from({length:32},(_,i)=>'0x'+(32+i).toString(16)+' online Fan/IO W\u00e4rmebereich '+i+' Werkbank Nord FW 1.1.88RC Heap 200KB Quality OK\n').join(''):data.command==='status'?('RPM=1200 <img src=x onerror="window.cliXss=1">\n'.repeat(20)):data.command==='reboot confirm'?'Restart scheduled\n':data.command+'\nhelp | info | status | heap | tasks | busdiag | modules | module 0x20 | routes | network | mqtt | log | io\n',command:data.command});}
  const session=sessions.get(id);if(session.command==='display-help'&&requests.filter(r=>Number(r.id)===id).length<=8)return route.fulfill({status:429,contentType:'application/json',body:JSON.stringify({ok:false,error:'BUSY'})});if(offset===182&&!busy.has(id)){busy.add(id);return route.fulfill({status:429,contentType:'application/json',body:JSON.stringify({ok:false,error:'BUSY'})});}
  if(session.command==='slow'){await new Promise(r=>setTimeout(r,300));}
  const bytes=Buffer.from(session.text,'utf8');let end=Math.min(offset+182,bytes.length),text;
  for(;;){try{text=new TextDecoder('utf-8',{fatal:true}).decode(bytes.subarray(offset,end));break;}catch(e){if(end<=offset)throw e;--end;}}
  const answer={ok:true,error:'OK',id:session.command==='badreply'?id+1:id,offset,total:bytes.length,count:end-offset,text};
  return route.fulfill({contentType:'application/json',body:JSON.stringify(answer)}).catch(()=>{});
 }
 if(url.pathname==='/')return route.fulfill({contentType:'text/html',body:`<!doctype html><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><style>:root{--ofe-font-ui:Arial,sans-serif}${shell}.nav{overflow:auto;flex-wrap:nowrap;max-width:100%}.nav>*{flex:none}</style>${theme}${statusHeader}<main><h1>Status</h1></main>`});
 return route.fulfill({contentType:'text/html',body:`<!doctype html><html data-ofe-theme="${light?'light':'dark'}"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><style>:root{--ofe-font-ui:Arial,sans-serif}${shell}.nav{overflow:auto;flex-wrap:nowrap;max-width:100%}.nav>*{flex:none}</style>${theme}<header><div class="brand">Open Fume Extractor</div><nav class="nav"><a class="btn secondary" href="/">Status</a><a class="btn secondary" href="/config">${de?'Netzwerk/System':'Network/System'}</a><a class="btn active" href="/cli">CLI</a></nav></header><main><div class="page-head"><div class="eyebrow">${de?'Diagnose':'Diagnostics'}</div><h1>CLI</h1></div>${html}</main><script>window.ofeCliGerman=${de};${js}</script>`});
 });
 await page.goto('http://ofe.test/');assert.equal(await page.locator('a[href="/cli"]').count(),1);await page.locator('a[href="/cli"]').click();
 await page.waitForFunction(()=>document.querySelectorAll('#cli-target option').length===14);
 assert.equal(await page.getAttribute('html','data-ofe-theme'),light?'light':'dark');
 if(width===390&&de&&!light){
   await page.fill('#cli-command','modules');await page.press('#cli-command','Enter');await page.waitForFunction(()=>!document.querySelector('#cli-target').disabled);
   const reply=await page.locator('#cli-output').textContent();assert(reply.includes('W\u00e4rmebereich 31')&&reply.includes('0x3f'));
   assert([...sessions.values()].some(s=>Buffer.byteLength(s.text,'utf8')>1023));
   for(const command of ['network','mqtt','routes','log','module 0x20']){await page.fill('#cli-command',command);await page.press('#cli-command','Enter');await page.waitForFunction(()=>!document.querySelector('#cli-target').disabled);assert(requests.some(r=>r.addr==='0'&&r.command===command));}
   await page.selectOption('#cli-target','65');await page.fill('#cli-command','display-help');await page.press('#cli-command','Enter');await page.waitForFunction(()=>!document.querySelector('#cli-target').disabled);
   assert((await page.locator('#cli-output').textContent()).includes('Display command 59'));
   assert(requests.filter(r=>r.command==='display-help').length>=9,'deferred display command was not retried');
   assert.equal(await page.locator('#cli-state').textContent(),'Abgeschlossen');
   let beforeRender=requests.length;page.once('dialog',d=>d.dismiss());await page.fill('#cli-command','render 4');await page.click('#cli-send');assert.equal(requests.length,beforeRender);
   page.once('dialog',d=>d.accept());await page.click('#cli-send');await page.waitForFunction(()=>!document.querySelector('#cli-target').disabled);assert(requests.some(r=>r.addr==='65'&&r.command==='render 4'));
   sessions.clear();requests.length=0;executions=0;
 }
 await page.selectOption('#cli-target','34');assert(await page.locator('#cli-send').isDisabled());assert.match(await page.locator('#cli-state').textContent(),de?/unterstützt/:/supported/);
 await page.selectOption('#cli-target','48');assert(await page.locator('#cli-send').isDisabled());
 for(const addr of ['33','64','65','80','96','16','17','49','66','67']){await page.selectOption('#cli-target',addr);assert(await page.locator('#cli-send').isEnabled());}
 await page.selectOption('#cli-target','32');await page.fill('#cli-command','status');await page.press('#cli-command','Enter');
 await page.waitForFunction(()=>!document.querySelector('#cli-target').disabled);
 assert.equal(executions,1);assert.equal(await page.evaluate(()=>window.cliXss||0),0);assert((await page.locator('#cli-output').textContent()).includes('<img src=x'));
 const total=Array.from(sessions.values())[0].text.length;assert.equal(total,940);assert(requests.filter(r=>Number(r.offset)>0).every(r=>r.command===''));
 await page.press('#cli-command','ArrowUp');assert.equal(await page.inputValue('#cli-command'),'status');
 await page.fill('#cli-command','badreply');await page.click('#cli-send');await page.waitForFunction(()=>!document.querySelector('#cli-target').disabled);assert.match(await page.locator('#cli-state').textContent(),de?/Ungültige/:/Invalid/);
 let before=requests.length;page.once('dialog',d=>d.dismiss());await page.fill('#cli-command','reboot confirm');await page.click('#cli-send');assert.equal(requests.length,before);
 page.once('dialog',d=>d.accept());await page.click('#cli-send');await page.waitForFunction(()=>!document.querySelector('#cli-target').disabled);assert((await page.locator('#cli-output').textContent()).includes('Restart scheduled'));
 await page.fill('#cli-command','slow');await page.click('#cli-send');assert(await page.locator('#cli-target').isDisabled());await page.click('#cli-cancel');await page.waitForFunction(()=>!document.querySelector('#cli-target').disabled);assert.match(await page.locator('#cli-state').textContent(),de?/Abgebrochen/:/Cancelled/);
 await page.waitForTimeout(350);
 assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth),'horizontal page overflow');
 if(light)assert.notEqual(await page.locator('#cli-target').evaluate(e=>getComputedStyle(e).backgroundColor),'rgb(16, 18, 22)');
 const boxes=await page.locator('#cli-target,#cli-command,#cli-send,#cli-cancel,#cli-clear,#cli-download,#cli-refresh').evaluateAll(es=>es.map(e=>{const r=e.getBoundingClientRect();return{x:r.x,y:r.y,right:r.right,bottom:r.bottom}}));
 for(const b of boxes)assert(b.x>=0&&b.right<=width+1,'control outside viewport');
 for(let i=0;i<boxes.length;i++)for(let j=i+1;j<boxes.length;j++)assert(!(boxes[i].x<boxes[j].right-1&&boxes[i].right>boxes[j].x+1&&boxes[i].y<boxes[j].bottom-1&&boxes[i].bottom>boxes[j].y+1),'overlapping controls');
 assert.deepEqual(errors,[]);
 await page.screenshot({path:path.join(out,`cli-${width}-${de?'de':'en'}-${light?'light':'dark'}.png`),fullPage:true});
 await page.click('#cli-clear');assert.equal(await page.locator('#cli-output').textContent(),'');await page.close();
}
console.log('PASS: CLI production markup/JS; 320/390/1440, DE/EN, dark/light, paging/retry/history/XSS/offline/legacy/cancel/reboot confirmation');
}finally{await browser.close();}})().catch(e=>{console.error(e);process.exitCode=1;});
