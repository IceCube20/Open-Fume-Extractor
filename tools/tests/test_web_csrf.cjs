const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const vm=require('node:vm');
const source=fs.readFileSync(path.join(__dirname,'../../OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src/WebShell.inc.h'),'utf8');
const raw=source.match(/R"CSRF\(([^]*?)\)CSRF"/)[1];
const code=raw.slice(raw.indexOf('(function'),raw.lastIndexOf('</script>'));
const sent=[],forms=[];
function form(action,method){return {action,method,children:[],querySelector(){return this.children[0]},appendChild(x){this.children.push(x)}}}
forms.push(form('http://mcu.local/save','post'),form('https://external.test/save','post'),form('http://mcu.local/search','get'));
class XHR {
  constructor(){this.headers={}}
  open(method,url){this.url=url}
  send(){sent.push(this)}
  setRequestHeader(k,v){this.headers[k]=v}
}
const window={OFE_CSRF:'test-token',fetch(u,o){sent.push({u,o});return Promise.resolve()}};
vm.runInNewContext(code,{window,Request,Headers,URL,XMLHttpRequest:XHR,location:{origin:'http://mcu.local'},document:{
  baseURI:'http://mcu.local/config',readyState:'complete',querySelectorAll(){return forms},createElement(){return {}}
}});
assert.equal(forms[0].children[0].value,'test-token');
assert.equal(forms[1].children.length,0);
assert.equal(forms[2].children.length,0);
for(const url of ['/save','http://mcu.local/save',new URL('http://mcu.local/save')]) {
  const options={method:'POST',headers:{'X-Test':'preserved'}};
  window.fetch(url,options);
  assert.equal(sent.at(-1).o.headers.get('X-CSRF-Token'),'test-token');
  assert.equal(sent.at(-1).o.headers.get('X-Test'),'preserved');
  assert.deepEqual(options.headers,{'X-Test':'preserved'});
}
for(const url of ['https://external.test/save','http://mcu.local.evil.test/save','//external.test/save','https://mcu.local/save']) {
  window.fetch(url,{method:'POST'});assert.equal(sent.at(-1).o.headers,undefined);
}
const request=new Request('http://mcu.local/save',{method:'POST',headers:{'X-Test':'request'}});
window.fetch(request);
assert.equal(sent.at(-1).o.headers.get('X-CSRF-Token'),'test-token');
assert.equal(sent.at(-1).o.headers.get('X-Test'),'request');
window.fetch(request,{method:'GET'});assert.equal(sent.at(-1).o.headers,undefined);
window.fetch('/state');assert.equal(sent.at(-1).o,undefined);
const xhr=new XHR();xhr.open('POST','/save');xhr.send();assert.equal(xhr.headers['X-CSRF-Token'],'test-token');
const remote=new XHR();remote.open('POST','https://external.test/save');remote.send();assert.deepEqual(remote.headers,{});
const reused=new XHR();reused.open('POST','/save');reused.open('POST','https://external.test/save');reused.send();assert.deepEqual(reused.headers,{});
console.log('PASS: real CSRF script: same-origin fetch/Request/XHR/forms, external origins excluded, GET excluded, headers/options preserved');
