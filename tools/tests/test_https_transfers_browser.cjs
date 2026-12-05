const assert=require('node:assert/strict'),fs=require('node:fs'),path=require('node:path'),os=require('node:os'),crypto=require('node:crypto');
const https=require('node:https'),{Readable}=require('node:stream'),{chromium}=require('playwright');
const src=path.join(__dirname,'../../OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src');
const helper=fs.readFileSync(path.join(src,'WebHttpsPolling.h'),'utf8').match(/R"POLL\(<script>([^]*?)<\/script>\)POLL"/)[1];
const shell=fs.readFileSync(path.join(src,'WebShell.inc.h'),'utf8'),raw=shell.match(/R"CSRF\(([^]*?)\)CSRF"/)[1];
const csrf=raw.slice(raw.indexOf('(function'),raw.lastIndexOf('</script>'));
const update=fs.readFileSync(path.join(src,'WebUpdate.inc.h'),'utf8');
const blob=JSON.parse('"'+update.match(/html \+= F\("(function postBlob[^]*?)"\);/)[1]+'"');
const identity=process.env.OFE_TLS_TEST_IDENTITY||path.join(os.tmpdir(),'ofe-tls-native');
const payload=Buffer.alloc(7*1024*1024);for(let i=0;i<payload.length;i++)payload[i]=i%251;
const sha=buffer=>crypto.createHash('sha256').update(buffer).digest('hex'),expected=sha(payload);
const auth='Basic '+Buffer.from('test:test').toString('base64');
const sockets=new Map();let seq=0,connections=0,evictions=0,haReads=0,polls=0,uploads=0,usbWrites=0,serverError=null;
const pause=ms=>new Promise(r=>setTimeout(r,ms));
const server=https.createServer({cert:fs.readFileSync(path.join(identity,'server.crt')),key:fs.readFileSync(path.join(identity,'server.key'))},async(req,res)=>{
 try{
  sockets.set(req.socket,++seq);const url=new URL(req.url,'https://fixture.test');
  if(req.headers.authorization!==auth){res.writeHead(401,{'WWW-Authenticate':'Basic realm="OFE fixture"'});return res.end('auth required')}
  if(req.method==='POST'&&req.headers['x-csrf-token']!=='test-token'){res.writeHead(403);return res.end('bad csrf token')}
  if(url.pathname==='/'){
   res.setHeader('Content-Type','text/html');
   return res.end('<!doctype html><title>HTTPS transfer fixture</title><script>window.OFE_CSRF="test-token";window.OFE_TLS_POLL_LANES=2;function u(a,b){return b;}'+csrf+'\n'+helper+'\n'+blob+'</script>');
  }
  if(url.pathname==='/favicon.ico'){res.writeHead(204);return res.end()}
  if(url.pathname==='/update/master/chunk'||url.pathname==='/usb/write/chunk'){
   const body=new Request('https://fixture.test'+req.url,{method:'POST',headers:req.headers,body:Readable.toWeb(req),duplex:'half'});
   const form=await body.formData(),file=form.get(url.pathname.startsWith('/update/')?'firmware':'chunk');
   assert(file&&file.name==='chunk.bin');const bytes=Buffer.from(await file.arrayBuffer());
   const offset=Number(url.searchParams.get('offset')||0);
   assert.equal(sha(bytes),sha(payload.subarray(offset,offset+bytes.length)));
   if(url.pathname.startsWith('/update/'))uploads++;else usbWrites++;
   res.setHeader('Content-Type','application/json');return res.end('{"ok":true}');
  }
  if(url.pathname==='/usb/file'){
   res.writeHead(200,{'Content-Type':'application/octet-stream','Content-Length':payload.length});
   for(let offset=0;offset<payload.length&&!res.destroyed;offset+=65536){
    if(!res.write(payload.subarray(offset,offset+65536)))await new Promise(r=>res.once('drain',r));
    await pause(8);
   }
   return res.end();
  }
  if(url.searchParams.has('ha'))haReads++;else polls++;
  res.writeHead(200,{'Content-Type':'application/json','Cache-Control':'no-store'});res.write('{"ok":');
  setTimeout(()=>{if(!res.destroyed)res.end('true}')},25);
 }catch(error){serverError=error;if(!res.headersSent)res.writeHead(500);res.end('fixture failure')}
});
server.on('secureConnection',socket=>{
 connections++;sockets.set(socket,++seq);socket.on('close',()=>sockets.delete(socket));
 if(sockets.size>4){const oldest=[...sockets].sort((a,b)=>a[1]-b[1])[0][0];sockets.delete(oldest);evictions++;oldest.destroy()}
});
(async()=>{
 await new Promise(r=>server.listen(0,'127.0.0.1',r));const base='https://127.0.0.1:'+server.address().port;
 const agent=new https.Agent({keepAlive:true,maxSockets:1,rejectUnauthorized:false});
 async function ha(){await new Promise((resolve,reject)=>{const request=https.get(base+'/state?ha=1',{agent,headers:{Authorization:auth},timeout:5000},r=>{r.resume();r.on('end',resolve);r.on('error',reject)});request.on('error',reject);request.on('timeout',()=>request.destroy(new Error('HA timeout')))})}
 const browser=await chromium.launch({headless:true,channel:'msedge'});let done=false,haErrors=0,traffic;
 try{
  await ha();const context=await browser.newContext({ignoreHTTPSErrors:true,httpCredentials:{username:'test',password:'test'}});
  const page=await context.newPage();await page.goto(base);await page.waitForTimeout(100);
  await page.evaluate(()=>Promise.all([fetch('/state').then(r=>r.json()),fetch('/led_state').then(r=>r.json())]));
  evictions=0;
  traffic=(async()=>{while(!done){try{await ha()}catch(e){haErrors++}await pause(30)}})();
  const result=await page.evaluate(async({size,expected})=>{
   let running=true,pollErrors=0,completed=0;
   const loops=['/state','/led_state'].map(url=>(async()=>{while(running){try{const r=await fetch(url,{cache:'no-store'});if(!(await r.json()).ok)throw Error('bad poll');completed++}catch(e){pollErrors++}await new Promise(r=>setTimeout(r,15))}})());
   try{
    const data=new Uint8Array(size);for(let i=0;i<data.length;i++)data[i]=i%251;
    await postBlob('/update/master/chunk?offset=0',new Blob([data]));
    for(let offset=0;offset<32768;offset+=8192){
     const form=new FormData();form.append('chunk',new Blob([data.slice(offset,offset+8192)]),'chunk.bin');
     const r=await fetch('/usb/write/chunk?token=fixture&offset='+offset,{method:'POST',body:form});if(!r.ok)throw Error(await r.text());await r.text();
    }
    const response=await fetch('/usb/file?token=fixture');if(!response.ok)throw Error(await response.text());
    const bytes=await response.arrayBuffer(),digest=await crypto.subtle.digest('SHA-256',bytes);
    const hash=[...new Uint8Array(digest)].map(x=>x.toString(16).padStart(2,'0')).join('');
    if(hash!==expected||bytes.byteLength!==size)throw Error('binary transfer hash/size mismatch');
    return {bytes:bytes.byteLength,hash,pollErrors,completed};
   }finally{running=false;await Promise.all(loops)}
  },{size:payload.length,expected});
  done=true;await traffic;
  assert.equal(serverError,null);assert.equal(result.pollErrors,0);assert(result.completed>5);assert.equal(haErrors,0);assert.equal(evictions,0);assert.equal(uploads,1);assert.equal(usbWrites,4);
  console.log('PASS: real Edge native firmware XHR/FormData upload, USB multipart writes and 7 MiB binary download with matching hashes, two live browser poll lanes and independent HA: '+JSON.stringify({...result,connections,evictions,haReads,haErrors,polls,uploads,usbWrites}));
  console.log('Local transport fixture, not a real MCU OTA/signature/flash or physical USB-stick validation.');
 }finally{done=true;if(traffic)await traffic;agent.destroy();await browser.close();for(const socket of sockets.keys())socket.destroy();await new Promise(r=>server.close(r))}
})().catch(error=>{console.error(error);server.close();process.exitCode=1});
