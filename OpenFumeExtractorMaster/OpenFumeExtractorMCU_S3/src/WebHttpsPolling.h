#pragma once

// Bound small read-only polls through response completion, not just headers.
// Do not buffer firmware/files or delay user commands behind background polls.
#define OFE_WEB_HTTPS_POLLING_SCRIPT R"POLL(<script>(()=>{
if(location.protocol!=='https:')return;
const original=window.fetch;
const paths=new Set(['/state','/led_state','/display-link/ble','/descriptors','/diagnostics/state','/diagnostics/events','/logic/list','/logic/json','/logic/runtime','/update/master/status','/update/module/status','/update/c6/status','/usb/status']);
const lanes=window.OFE_TLS_POLL_LANES===2?2:1;
const tails=Array.from({length:lanes},()=>Promise.resolve());let pending=0,next=0;
function poll(input,options){
  try{
    const request=typeof Request!=='undefined'&&input instanceof Request;
    const method=options&&options.method!==undefined?options.method:(request?input.method:'GET');
    const url=new URL(request?input.url:input,document.baseURI);
    return String(method).toUpperCase()==='GET'&&url.origin===location.origin&&paths.has(url.pathname);
  }catch(e){return false}
}
async function complete(response){
  if(!response.body)return;
  const reader=response.clone().body.getReader();let bytes=0;
  try{
    for(;;){
      const chunk=await reader.read();if(chunk.done)break;
      bytes+=chunk.value.byteLength;
      if(bytes>512*1024){reader.cancel().catch(()=>{});break;}
    }
  }finally{reader.releaseLock();}
}
window.fetch=function(input,options){
  if(!poll(input,options))return original.call(window,input,options);
  if(pending>=8)return Promise.reject(new DOMException('Background poll queue busy','AbortError'));
  ++pending;
  const lane=next++%lanes;
  const signal=options&&options.signal!==undefined?options.signal:(typeof Request!=='undefined'&&input instanceof Request?input.signal:null);
  async function send(){
    if(signal&&signal.aborted)throw signal.reason||new DOMException('Aborted','AbortError');
    const response=await original.call(window,input,options);
    await complete(response);return response;
  }
  function dispatch(){
    if(typeof navigator!=='undefined'&&navigator.locks&&typeof navigator.locks.request==='function')
      return navigator.locks.request('ofe-https-background-poll'+(lanes===1?'':'-'+lane),send);
    return send();
  }
  const result=tails[lane].then(dispatch).finally(()=>{--pending});
  tails[lane]=result.catch(()=>{});return result;
};
})();</script>)POLL"
