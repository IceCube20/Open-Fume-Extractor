const assert=require('node:assert/strict'),fs=require('node:fs'),path=require('node:path'),vm=require('node:vm');
const raw=fs.readFileSync(path.join(__dirname,'../../OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src/WebHttpsPolling.h'),'utf8');
const code=raw.match(/R"POLL\(<script>([^]*?)<\/script>\)POLL"/)[1];
const sleep=ms=>new Promise(resolve=>setTimeout(resolve,ms));
function context(fetch,extra={}){
 const window={fetch,OFE_TLS_POLL_LANES:extra.lanes};
 vm.runInNewContext(code,{window,Request,Headers,URL,DOMException,location:{protocol:'https:',origin:'https://mcu.test'},document:{baseURI:'https://mcu.test/config'},...extra});
 return window;
}
(async()=>{
 let active=0,max=0,started=[],finished=0;
 const original=async(input,options)=>{
  started.push({input,options});active++;max=Math.max(max,active);
  return new Response(new ReadableStream({start(controller){
   controller.enqueue(new TextEncoder().encode('{"ok":'));
   setTimeout(()=>{controller.enqueue(new TextEncoder().encode('true}'));controller.close();active--;finished++;},20);
  }}),{headers:{'Content-Type':'application/json','X-Test':'kept'}});
 };
 const w=context(original),options={headers:{'X-Test':'original'},cache:'no-store'};
 const requests=['/state','/led_state?lan_activity=1',new Request('https://mcu.test/display-link/ble?brief=1'),'/logic/list','/logic/json?slot=1','/logic/json?slot=2','/logic/json?slot=3','/descriptors'];
 const responses=await Promise.all(requests.map(u=>w.fetch(u,options)));
 assert.equal(max,1,'gate must cover bodies, not just headers');assert.equal(finished,requests.length);
 assert.deepEqual(await Promise.all(responses.map(r=>r.json())),requests.map(()=>({ok:true})));
 assert.equal(started[0].options,options);assert.equal(started[2].input,requests[2]);
 assert.equal(responses[0].headers.get('X-Test'),'kept');
 let bypass=[];const passthrough=context((...args)=>{bypass.push(args);return Promise.resolve(new Response('ok'))});
 for(const [url,opts] of [['/usb/download?path=large.bin',{}],['/update/master/chunk',{method:'POST'}],['/state',{method:'POST'}],['https://external.test/state',{}],['/config/export',{}]])await passthrough.fetch(url,opts);
 assert.equal(bypass.length,5);
 const http=context(original,{location:{protocol:'http:',origin:'http://mcu.test'}});assert.equal(http.fetch,original);
 let calls=0;const recovering=context(async()=>{if(++calls===1)throw new Error('network down');return new Response('{}')});
 const failed=recovering.fetch('/state'),good=recovering.fetch('/led_state');
 await assert.rejects(failed,/network down/);assert.equal((await good).status,200);
 let release;const blocked=context(async()=>{await new Promise(r=>release=r);return new Response('{}')});
 const abort=new AbortController(),first=blocked.fetch('/state'),aborted=blocked.fetch('/led_state',{signal:abort.signal});
 const rejected=assert.rejects(aborted,e=>e.name==='AbortError');abort.abort();await sleep(0);release();await first;await rejected;
 let overflowRelease;const bounded=context(async()=>{await new Promise(r=>overflowRelease=r);return new Response('{}')});
 const pending=Array.from({length:12},()=>bounded.fetch('/state'));
 const settled=Promise.allSettled(pending);await sleep(0);
 for(let i=0;i<8;i++){overflowRelease();await sleep(2)}
 const results=await settled;assert.equal(results.filter(x=>x.status==='fulfilled').length,8);assert.equal(results.filter(x=>x.status==='rejected').length,4);
 let turn=Promise.resolve(),locks=0;
 const navigator={locks:{request(name,fn){assert.equal(name,'ofe-https-background-poll');locks++;const task=turn.then(fn);turn=task.catch(()=>{});return task}}};
 active=max=0;const one=context(original,{navigator}),two=context(original,{navigator});
 await Promise.all([one.fetch('/state'),two.fetch('/led_state'),one.fetch('/display-link/ble')]);
 assert.equal(max,1);assert.equal(locks,3);
 active=max=0;
 const parallel=context(original,{lanes:2});
 await Promise.all(Array.from({length:6},(_,i)=>parallel.fetch(i%2?'/led_state':'/state')));
 assert.equal(max,2,'P4 must support two concurrent complete-body background polls');
 const large=context(async()=>new Response(new Uint8Array(600*1024)));
 const oversized=await Promise.race([large.fetch('/state'),sleep(1000).then(()=>{throw new Error('large response cancel deadlock')})]);
 assert.equal((await oversized.arrayBuffer()).byteLength,600*1024);
 const shell=fs.readFileSync(path.join(__dirname,'../../OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src/WebShell.inc.h'),'utf8');
 const csrfRaw=shell.match(/R"CSRF\(([^]*?)\)CSRF"/)[1];
 const csrf=csrfRaw.slice(csrfRaw.indexOf('(function'),csrfRaw.lastIndexOf('</script>'));
 const sent=[],secureWindow={OFE_CSRF:'test-token',fetch:async(u,o)=>{sent.push({u,o});return new Response('{}')}};
 class XHR{open(){}send(){}setRequestHeader(){}}
 const globals={window:secureWindow,Request,Headers,URL,DOMException,XMLHttpRequest:XHR,
  location:{protocol:'https:',origin:'https://mcu.test'},document:{baseURI:'https://mcu.test/config',readyState:'complete',querySelectorAll(){return []}}};
 vm.runInNewContext(csrf,globals);vm.runInNewContext(code,globals);
 const control={method:'POST',headers:{Authorization:'Basic test', 'X-Test':'kept'}};
 await secureWindow.fetch('/config/eco',control);
 assert.equal(sent[0].o.headers.get('X-CSRF-Token'),'test-token');
 assert.equal(sent[0].o.headers.get('Authorization'),'Basic test');assert.equal(control.headers['X-CSRF-Token'],undefined);
 await secureWindow.fetch('/state',{headers:{Authorization:'Basic read'}});
 assert.deepEqual(sent[1].o.headers,{Authorization:'Basic read'});
 console.log('PASS: actual HTTPS polling script: full-body serialization, unchanged Response/Request/options, HTTP/remote/control/file bypass, failure/abort recovery, bounded queue and clone, cross-tab locks');
})().catch(e=>{console.error(e);process.exitCode=1});
