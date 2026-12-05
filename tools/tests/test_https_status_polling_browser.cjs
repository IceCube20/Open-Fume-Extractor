const assert=require('node:assert/strict'),fs=require('node:fs'),path=require('node:path'),os=require('node:os');
const https=require('node:https'),{chromium}=require('playwright');
const src=path.join(__dirname,'../../OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src');
const helper=fs.readFileSync(path.join(src,'WebHttpsPolling.h'),'utf8').match(/R"POLL\(<script>([^]*?)<\/script>\)POLL"/)[1];
const partial=helper.replace("'/descriptors',",'').replace("'/logic/list','/logic/json',",'');
assert(!partial.includes("'/logic/json'"));
const status=fs.readFileSync(path.join(src,'WebStatus.inc.h'),'utf8');
const start=status.indexOf('async function loadLogicSummary('),end=status.indexOf('function renderRules(',start);
assert(start>0&&end>start);
const summary='let logicSummaryLast=0,logicSummaryCache=null;function renderLogicSummary(){}'+status.slice(start,end);
const parallelSummary=summary.replace("if(location.protocol==='https:')",'if(false)');
const identity=process.env.OFE_TLS_TEST_IDENTITY||path.join(os.tmpdir(),'ofe-tls-native');
const sockets=new Map();let seq=0,connections=0,evictions=0,activeBrowser=0,maxBrowser=0,haCalls=0,slots=3;
const delay=ms=>new Promise(r=>setTimeout(r,ms));
const server=https.createServer({cert:fs.readFileSync(path.join(identity,'server.crt')),key:fs.readFileSync(path.join(identity,'server.key'))},(req,res)=>{
 sockets.set(req.socket,++seq);const url=new URL(req.url,'https://local.test');
 if(url.pathname==='/')return res.end('<!doctype html><title>Status polling test</title><script>'+(url.searchParams.has('fixed')?helper+'\n'+summary:partial+'\n'+parallelSummary)+'</script>');
 if(url.pathname==='/favicon.ico'){res.writeHead(204);return res.end()}
 const ha=url.searchParams.has('ha');if(ha)haCalls++;else{activeBrowser++;maxBrowser=Math.max(maxBrowser,activeBrowser);res.once('close',()=>activeBrowser--)}
 const data=url.pathname==='/logic/list'?{active:1,items:Array.from({length:slots},(_,slot)=>({used:true,slot,name:'test'}))}:
  url.pathname==='/logic/json'?{schema:1,nodes:[],links:[]}:url.pathname==='/descriptors'?{modules:[]}:{ok:true};
 data.padding='x'.repeat(url.pathname==='/state'?37*1024:1000);
 const body=JSON.stringify(data);res.writeHead(200,{'Content-Type':'application/json','Cache-Control':'no-store'});res.write(body.slice(0,100));
 setTimeout(()=>{if(!res.destroyed)res.end(body.slice(100))},25);
});
server.on('secureConnection',socket=>{
 connections++;sockets.set(socket,++seq);socket.on('close',()=>sockets.delete(socket));
 if(sockets.size>2){const oldest=[...sockets].sort((a,b)=>a[1]-b[1])[0][0];sockets.delete(oldest);evictions++;oldest.destroy()}
});
(async()=>{
 await new Promise(r=>server.listen(0,'127.0.0.1',r));const base='https://127.0.0.1:'+server.address().port;
 const browser=await chromium.launch({headless:true,channel:'msedge'});const results={};
 try{
  for(const fixed of [false,true]){
   for(const socket of sockets.keys())socket.destroy();sockets.clear();
   connections=evictions=activeBrowser=maxBrowser=haCalls=0;
   const agent=new https.Agent({keepAlive:true,maxSockets:1,rejectUnauthorized:false});
   async function ha(){await new Promise((resolve,reject)=>{const r=https.get(base+'/state?ha=1',{agent,timeout:3000},response=>{response.resume();response.on('end',resolve);response.on('error',reject)});r.on('error',reject);r.on('timeout',()=>r.destroy(new Error('timeout')))})}
   await ha();const context=await browser.newContext({ignoreHTTPSErrors:true});const page=await context.newPage();await page.goto(base+(fixed?'/?fixed=1':'/'));
   let done=false,haErrors=0;
   const traffic=(async()=>{while(!done){try{await ha()}catch(e){haErrors++}await delay(50)}})();
   try{
    const result=await page.evaluate(async()=>{
     let errors=0,reads=0;
     async function read(url){try{const r=await fetch(url,{cache:'no-store'});await r.json();reads++}catch(e){errors++}}
     for(let cycle=0;cycle<8;cycle++){
      await Promise.all([read('/state'),read('/led_state'),read('/display-link/ble?brief=1'),read('/usb/status'),read('/descriptors'),loadLogicSummary(true)]);
      await new Promise(r=>setTimeout(r,60));
     }
     return {errors,reads,definitions:logicSummaryCache&&logicSummaryCache.length};
    });
    done=true;await traffic;
    Object.assign(result,{haErrors,haCalls,connections,evictions,maxBrowser});results[fixed?'full':'partial']=result;
    if(fixed){
     assert.equal(result.errors,0);assert.equal(result.haErrors,0);assert.equal(result.definitions,3);assert.equal(result.maxBrowser,1);assert.equal(result.evictions,0);assert.equal(result.connections,2);
     slots=32;
     const count=await page.evaluate(async()=>{await Promise.all([loadLogicSummary(true),fetch('/state').then(r=>r.json()),fetch('/led_state').then(r=>r.json())]);return logicSummaryCache.length});
     assert.equal(count,32,'maximum definition count must not overflow the bounded poll queue');
     assert.equal(maxBrowser,1);result.maximumDefinitions=count;slots=3;
    }
   }finally{done=true;await traffic;agent.destroy();await context.close();await delay(100)}
  }
  assert(results.partial.evictions>0);assert(results.partial.connections>results.full.connections);
  console.log('PASS: actual loadLogicSummary with three used definitions and maximum 32, descriptors, state/LED/USB/header polls and independent serialized HA client over real TLS/two-slot LRU model: '+JSON.stringify(results));
  console.log('Local transport regression only; no ESP32 CPU/heap or complete SDK behavior claim.');
 }finally{await browser.close();for(const socket of sockets.keys())socket.destroy();await new Promise(r=>server.close(r))}
})().catch(error=>{console.error(error);server.close();process.exitCode=1});
