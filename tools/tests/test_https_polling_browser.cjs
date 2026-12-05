const assert=require('node:assert/strict'),fs=require('node:fs'),path=require('node:path'),os=require('node:os');
const https=require('node:https'),{chromium}=require('playwright');
const source=fs.readFileSync(path.join(__dirname,'../../OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src/WebHttpsPolling.h'),'utf8');
const script=source.match(/R"POLL\(<script>([^]*?)<\/script>\)POLL"/)[1];
const identity=process.env.OFE_TLS_TEST_IDENTITY||path.join(os.tmpdir(),'ofe-tls-native');
const sockets=new Map();let sequence=0,connections=0,requests=0,evictions=0,active=0,maxActive=0;
const server=https.createServer({cert:fs.readFileSync(path.join(identity,'server.crt')),key:fs.readFileSync(path.join(identity,'server.key'))},(req,res)=>{
 sockets.set(req.socket,++sequence);
 const url=new URL(req.url,'https://local.test');
 if(url.pathname==='/'){
  res.writeHead(200,{'Content-Type':'text/html'});
  return res.end('<!doctype html><meta charset="utf-8"><title>HTTPS polling regression</title>'+(url.searchParams.has('fixed')?'<script>'+script+'</script>':''));
 }
 if(url.pathname==='/favicon.ico'){res.writeHead(204);return res.end()}
 requests++;active++;maxActive=Math.max(maxActive,active);
 res.once('close',()=>active--);
 res.writeHead(200,{'Content-Type':'application/json','Cache-Control':'no-store'});
 res.write('{"ok":true,"data":"');
 setTimeout(()=>{if(!res.destroyed)res.end('x'.repeat(37*1024)+'"}')},40);
});
server.on('secureConnection',socket=>{
 connections++;sockets.set(socket,++sequence);socket.setNoDelay(true);
 socket.on('close',()=>sockets.delete(socket));
 if(sockets.size>2){
  const oldest=[...sockets].sort((a,b)=>a[1]-b[1])[0][0];
  sockets.delete(oldest);evictions++;oldest.destroy();
 }
});
function snapshot(){return {connections,requests,evictions,maxActive}}
const timeout=ms=>new Promise(r=>setTimeout(r,ms));
(async()=>{
 await new Promise(r=>server.listen(0,'127.0.0.1',r));
 const base='https://127.0.0.1:'+server.address().port;
 const browser=await chromium.launch({headless:true,channel:'msedge'});
 try{
  const results={};
  for(const fixed of [false,true]){
   for(const socket of sockets.keys())socket.destroy();sockets.clear();
   connections=requests=evictions=active=maxActive=0;
   const context=await browser.newContext({ignoreHTTPSErrors:true});
   const page=await context.newPage();await page.goto(base+(fixed?'/?fixed=1':'/'));
   results[fixed?'fixed':'baseline']=await page.evaluate(async()=>{
    let failures=0,received=0;
    for(let batch=0;batch<12;batch++){
     await Promise.all(['/state','/led_state?lan_activity=1','/display-link/ble?brief=1'].map(async url=>{
      try{const r=await fetch(url,{cache:'no-store'}),d=await r.json();if(d.ok)received++;else failures++}catch(e){failures++}
     }));
    }
    return {failures,received};
   });
   Object.assign(results[fixed?'fixed':'baseline'],snapshot());
   if(fixed){
    assert.equal(results.fixed.failures,0);assert.equal(results.fixed.received,36);
    assert.equal(results.fixed.maxActive,1,'full-body browser polls must be serialized');
    assert.equal(results.fixed.evictions,0);
    assert(results.fixed.connections<=2,'browser should retain its TLS connection');
    const tab=await context.newPage();await tab.goto(base+'/?fixed=1');
    const before=connections;maxActive=0;
    await Promise.all([page,tab].map(p=>p.evaluate(async()=>{
     for(let i=0;i<6;i++){const r=await fetch('/state');if(!(await r.json()).ok)throw Error('invalid response')}
    })));
    assert.equal(maxActive,1,'real Web Locks must coordinate two tabs through body completion');
    assert.equal(connections,before,'steady polls across two tabs must reuse existing TLS sockets');
    results.twoTabs={additionalConnections:connections-before,maxActive};
   }
   await context.close();await timeout(100);
  }
  assert(results.baseline.connections>results.fixed.connections);
  assert(results.baseline.evictions>0,'baseline must exercise the two-socket churn model');
  console.log('PASS: actual firmware script in Edge with real TLS, 37 KiB chunked replies, two-socket LRU model and cross-tab Web Locks: '+JSON.stringify(results));
  console.log('This local LRU model is not an ESP32 CPU/heap measurement or hardware approval.');
 }finally{
  await browser.close();for(const socket of sockets.keys())socket.destroy();await new Promise(r=>server.close(r));
 }
})().catch(error=>{console.error(error);server.close();process.exitCode=1});
