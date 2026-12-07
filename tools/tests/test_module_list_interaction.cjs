'use strict';
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const modules=process.env.OFE_NODE_MODULES||'C:/Program Files/WindowsApps/OpenAI.CodexPrimaryRuntime.v26-1204-27-0_26.1204.27.0_x64__3k8sg7r9htsxt/dependencies/node/node_modules';
const {chromium}=require(path.join(modules,'playwright'));
const source=fs.readFileSync(path.resolve(__dirname,'../../OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src/WebStatus.inc.h'),'utf8');
const lines=source.split(/\r?\n/);
const rows=lines.find(l=>l.startsWith("let rows='';(d.modules"));
const commit=lines.find(l=>l.startsWith('if(!connectionWarningSaving'));
const controlSource=source.includes('// Module list controls.')?source.split('// Module list controls.')[1].split('// End module list controls.')[0]:lines.filter(l=>l.startsWith('let connectionWarningSaving=')||l.startsWith('let moduleLocateSaving=')||l.startsWith('function moduleLocateButton(')||l.startsWith('async function toggleModuleLocate(')||l.startsWith('async function saveConnectionWarnings(')).join('\n');
const fixture=[0,1].map((n)=>({addr:16+n,uid:'000000000000000'+n,fw:'test',online:true,telemetry_valid:true,module_cpu_load_pct:1,
 type_name:'Module '+n,connection_warnings_supported:true,connection_warnings_enabled:true,locate_supported:true,locate_active:false}));
async function setup(browser,width){
 const page=await browser.newPage({viewport:{width,height:700},hasTouch:width<500});
 const errors=[];page.on('pageerror',e=>errors.push(e.message));
 await page.setContent('<style>body{margin:8px}table{border-collapse:collapse;font:12px Arial}td{padding:3px}input.label-edit{width:50px}button{width:38px;height:38px;padding:8px}svg{width:20px;height:20px}.connection-monitor-control{display:flex;width:38px;height:38px;align-items:center;justify-content:center}.connection-monitor-toggle{width:18px;height:18px}.table-wrap{overflow:auto;width:100%}.module-list-actions{display:flex}</style><div class="table-wrap"><table><tbody id="mt"></tbody></table></div>');
 await page.addScriptTag({content:`
 let uiLang='de',posts=[],alerts=[],pending=[],waitPosts=false;
 let state=${JSON.stringify(fixture)};
 const t=k=>k,moduleRoleText=()=>'-',moduleListType=m=>m.type_name,kb=()=>'-',ups=()=>'-',commText=()=> 'OK',commClass=()=> 'on',commTitle=()=> 'RS485',hx=n=>'0x'+n.toString(16);
 function load(){}function saveLabel(){}function rebootModule(){}
 window.alert=s=>alerts.push(s);
 window.fetch=async(url,request)=>{
  const post={url,uid:request.body.get('uid'),enabled:request.body.get('enabled')};posts.push(post);
  if(waitPosts)await new Promise(resolve=>pending.push(resolve));
  const m=state.find(m=>m.uid===post.uid);
  if(url==='/module/locate')m.locate_active=post.enabled==='1';else m.connection_warnings_enabled=post.enabled==='1';
  return {ok:true,text:async()=>''};
 };
 ${controlSource}
 function revision(){return typeof moduleControlRevision==='undefined'?0:moduleControlRevision;}
 function refresh(data=state,version=revision()){
  const moduleListRevision=version;const d={modules:data};${rows}\n${commit}
 }
 refresh();
 `});
 return {page,errors};
}
(async()=>{
 const browser=await chromium.launch({channel:'msedge',headless:true});
 try{
  for(const width of [390,1440]){
   const {page,errors}=await setup(browser,width);
   for(const selector of ['.module-locate-button','.connection-monitor-toggle','.connection-monitor-control']){
    const target=page.locator(selector).first();await target.scrollIntoViewIfNeeded();
    const box=await target.boundingBox(),before=await page.evaluate(()=>posts.length);
    await page.mouse.move(box.x+box.width/2,box.y+box.height/2);await page.mouse.down();
    await page.evaluate(()=>{window.original=document.querySelector('.module-locate-button');for(let i=0;i<4;i++){state[0].module_cpu_load_pct++;refresh();}});
    await page.mouse.up();
    await page.waitForTimeout(100);
    assert.equal(await page.evaluate(()=>posts.length),before+1,selector+' must accept the FIRST click across polling at '+width);
    assert(await page.evaluate(()=>window.original===document.querySelector('.module-locate-button')),'Controls retain identity');
   }
   for(const selector of ['.module-locate-button','.connection-monitor-toggle']){
    const target=page.locator(selector).first();await target.focus();
    const before=await page.evaluate(()=>posts.length);
    await page.keyboard.down('Space');await page.evaluate(()=>{state[0].module_cpu_load_pct++;refresh();});await page.keyboard.up('Space');
    await page.waitForFunction(count=>posts.length===count+1,before);
    assert.equal(await page.evaluate(()=>posts.length),before+1,'First keyboard activation survives refresh');
   }
   if(width<500){
    const session=await page.context().newCDPSession(page);
    for(const selector of ['.module-locate-button','.connection-monitor-toggle']){
     const target=page.locator(selector).first();await target.scrollIntoViewIfNeeded();const box=await target.boundingBox();
     const before=await page.evaluate(()=>posts.length);
     await session.send('Input.dispatchTouchEvent',{type:'touchStart',touchPoints:[{x:box.x+box.width/2,y:box.y+box.height/2,id:0}]});
     await page.evaluate(()=>{state[0].module_cpu_load_pct++;refresh();});
     await session.send('Input.dispatchTouchEvent',{type:'touchEnd',touchPoints:[]});
     await page.waitForFunction(count=>posts.length===count+1,before);
     assert.equal(await page.evaluate(()=>posts.length),before+1,'First touch tap survives refresh');
    }
    await session.detach();
   }
   // A poll captured before POST, or while POST was in flight, must not undo the accepted change.
   await page.evaluate(()=>{window.pre=structuredClone(state);window.preVersion=revision();waitPosts=true;});
   await page.locator('.module-locate-button').first().click();
   await page.waitForFunction(()=>pending.length===1);
   await page.evaluate(()=>{window.duringVersion=revision();window.during=structuredClone(state);pending.shift()();});
   await page.waitForFunction(()=>!moduleLocateSaving);
   const pressed=await page.locator('.module-locate-button').first().getAttribute('aria-pressed');
   await page.evaluate(()=>{refresh(pre,preVersion);refresh(during,duringVersion);});
   assert.equal(await page.locator('.module-locate-button').first().getAttribute('aria-pressed'),pressed,'Stale pre-/in-flight status rejected');
   await page.evaluate(()=>{waitPosts=false;refresh();});
   assert.equal(await page.locator('.module-locate-button').first().getAttribute('aria-pressed'),pressed,'Fresh status confirms accepted value');
   // Independent modules may be changed while another request is waiting.
   await page.evaluate(()=>waitPosts=true);
   await page.locator('.connection-monitor-toggle').first().click();
   await page.locator('.connection-monitor-toggle').last().click();
   await page.waitForFunction(()=>pending.length===2);
   await page.evaluate(()=>{pending.splice(0).forEach(resolve=>resolve());waitPosts=false;});
   await page.waitForFunction(()=>!connectionWarningSaving);
   await page.evaluate(()=>refresh());
   await page.waitForFunction(()=>moduleListPointer===null);
   // Cancelled gestures must release the refresh guard.
   await page.locator('.module-locate-button').first().dispatchEvent('pointerdown',{pointerId:99});
   await page.locator('.module-locate-button').first().dispatchEvent('pointercancel',{pointerId:99});
   assert(await page.evaluate(()=>moduleListPointer===null));
   // Telemetry changes without replacing keyboard-focused controls, rows follow UID after readdressing.
   await page.locator('.module-locate-button').first().focus();
   await page.evaluate(()=>{window.focused=document.activeElement;state[0].module_cpu_load_pct=87;refresh();});
   assert(await page.evaluate(()=>document.activeElement===window.focused));
   assert((await page.locator('#mt tr').first().textContent()).includes('87%'));
   await page.evaluate(()=>{state[0].addr=0x40;state.reverse();refresh();});
   const targetUid=await page.locator('.module-locate-button').first().getAttribute('data-uid');
   await page.locator('.module-locate-button').first().click();
   assert.equal(await page.evaluate(()=>posts.at(-1).uid),targetUid);
   await page.waitForFunction(()=>moduleListPointer===null&&!moduleLocateSaving);
   await page.evaluate(()=>{state[0].online=false;refresh();});
   assert.equal(await page.locator('.connection-monitor-toggle').count(),1);
   assert(await page.locator('.module-locate-button').first().isDisabled());
   await page.evaluate(()=>{state=[];refresh();});assert.equal(await page.locator('#mt tr').count(),1);
   assert.deepEqual(errors,[]);
   await page.close();
  }
 }finally{await browser.close();}
 console.log('PASS: first mouse/label/touch/keyboard clicks across refresh, stable controls, cancelled gestures, stale pre-/in-flight polls, concurrent UIDs, focus, telemetry, readdressing and offline/removal');
})().catch(error=>{console.error(error);process.exitCode=1;});
